// Event log (see event_log.h).
#include "app.h"
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include <esp_system.h>
#include <stdarg.h>

namespace {

constexpr uint32_t LOG_MAGIC = 0xDB10C0DF;  // change it with the layout of SavedLog
constexpr time_t CLOCK_SET = 1700000000;     // earlier than this: no time from NTP yet

// RTC_NOINIT: not cleared by a restart, so the log outlives a firmware update
// or a crash. After a power cut it holds garbage, and the copy in flash is used.
struct SavedLog {
  uint32_t magic;
  uint16_t head;   // next slot to write
  uint16_t count;
  EventEntry entries[EVENT_LOG_SIZE];
};
RTC_NOINIT_ATTR SavedLog saved;

SemaphoreHandle_t logMutex = nullptr;
volatile uint32_t version = 1;      // goes up with every change
volatile uint32_t eventsAdded = 0;  // goes up with every new event

// Events from before the clock was set get their time once it is.
uint32_t loggedAtSec[EVENT_LOG_SIZE];  // uptime when logged, per slot of saved.entries
int eventsThisBoot = 0;
bool timesMissing = false;

// ---------------------------------------------------------------- flash copy
// The whole log goes into the next 4 KB sector of the "spiffs" partition (which
// nothing else uses) each time, so the writes spread over all its sectors and
// the previous copy is still there if the power goes halfway. The header is
// written last: a sector without a good one is skipped.
constexpr uint32_t FLASH_MAGIC = 0xDB10F1A5;
constexpr uint32_t SECTOR_SIZE = 4096;
constexpr unsigned long SAVE_DELAY_MS = 10000;  // events close together share one write

struct FlashHeader {
  uint32_t magic;
  uint32_t seq;   // goes up with every save: the highest is the newest
  uint32_t size;  // sizeof(SavedLog), so another layout isn't read
  uint32_t crc;
};
static_assert(sizeof(FlashHeader) + sizeof(SavedLog) <= SECTOR_SIZE, "the event log must fit one flash sector");

const esp_partition_t* store = nullptr;
int lastSector = -1;
uint32_t lastSeq = 0;
bool unsaved = false;
unsigned long unsavedSinceMs = 0;

bool rangesOk() {
  return saved.head < EVENT_LOG_SIZE && saved.count <= EVENT_LOG_SIZE;
}

uint32_t logCrc() {
  return esp_rom_crc32_le(0, (const uint8_t*)&saved, sizeof(saved));
}

// The newest copy with a sequence number below `below`; -1 if there is none.
int newestSector(uint32_t below, FlashHeader& found) {
  int best = -1;
  for (int i = 0; i < (int)(store->size / SECTOR_SIZE); i++) {
    FlashHeader h;
    if (esp_partition_read(store, i * SECTOR_SIZE, &h, sizeof(h)) != ESP_OK) continue;
    if (h.magic != FLASH_MAGIC || h.seq >= below || (best >= 0 && h.seq < found.seq)) continue;
    best = i;
    found = h;
  }
  return best;
}

void openStore() {
  store = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!store) return;
  FlashHeader h;
  lastSector = newestSector(UINT32_MAX, h);
  if (lastSector >= 0) lastSeq = h.seq;
}

// Replaces the log with the newest good copy. False if there is none.
bool loadFromFlash() {
  if (!store) return false;
  FlashHeader h;
  uint32_t below = UINT32_MAX;
  for (int sector; (sector = newestSector(below, h)) >= 0; below = h.seq) {
    if (h.size != sizeof(saved)) continue;
    if (esp_partition_read(store, sector * SECTOR_SIZE + sizeof(h), &saved, sizeof(saved)) == ESP_OK &&
        logCrc() == h.crc && rangesOk()) {
      saved.magic = LOG_MAGIC;
      return true;
    }
    saved.magic = 0;  // half a log is worse than none
  }
  return false;
}

void markUnsaved() {
  if (!unsaved) unsavedSinceMs = millis();
  unsaved = true;
}

void saveToFlash() {
  xSemaphoreTake(logMutex, portMAX_DELAY);
  unsaved = false;
  int sector = (lastSector + 1) % (int)(store->size / SECTOR_SIZE);
  uint32_t at = sector * SECTOR_SIZE;
  FlashHeader h = {FLASH_MAGIC, lastSeq + 1, sizeof(saved), logCrc()};
  bool ok = esp_partition_erase_range(store, at, SECTOR_SIZE) == ESP_OK &&
            esp_partition_write(store, at + sizeof(h), &saved, sizeof(saved)) == ESP_OK &&
            esp_partition_write(store, at, &h, sizeof(h)) == ESP_OK;
  lastSector = sector;  // after a failure the next try uses another sector
  if (ok) lastSeq = h.seq;
  else markUnsaved();
  xSemaphoreGive(logMutex);
}

// Once the clock is set: times for the events logged before it was.
void fillInTimes(time_t now) {
  xSemaphoreTake(logMutex, portMAX_DELAY);
  uint32_t uptime = millis() / 1000UL;
  for (int i = 0; i < eventsThisBoot; i++) {
    int idx = (saved.head - 1 - i + 2 * EVENT_LOG_SIZE) % EVENT_LOG_SIZE;
    if (!saved.entries[idx].time) saved.entries[idx].time = (uint32_t)now - (uptime - loggedAtSec[idx]);
  }
  timesMissing = false;
  version = version + 1;
  markUnsaved();
  xSemaphoreGive(logMutex);
}

const char* resetReasonText(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_SW:       return "restart";
    case ESP_RST_PANIC:    return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "watchdog";
    case ESP_RST_BROWNOUT: return "low power (brownout)";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_EXT:      return "reset button";
    default:               return "unknown reason";
  }
}

// ---------------------------------------------------------------- page
int pageOffset = 0;  // how many of the newest events are skipped (paging)
int pageShown = 0;   // how many fit on the page drawn last
uint32_t drawnVersion = 0;
uint32_t drawnAdded = 0;
int drawnOffset = -1;
uint32_t drawnMinute = 0;

constexpr int CARD_Y = PAGE_ROW1_Y;
constexpr int CARD_H = SCREEN_H - NAV_H - 8 - CARD_Y;
constexpr int EVENTS_H = CARD_H - 30;  // below it is the paging hint
constexpr int LINE_H = 17;
constexpr int ENTRY_GAP = 4;
constexpr int TEXT_X = 72;
constexpr int TEXT_W = 222 - TEXT_X;

// Example events for the screenshot, one of each kind and length.
bool preview = false;
const EventEntry EXAMPLES[] = {
    {0, EV_OK, "Print finished: auto_cali_for_user_param.gcode"},
    {0, EV_ALERT, "Print failed: Benchy.3mf"},
    {0, EV_OK, "WiFi connected, 192.168.100.200"},
    {0, EV_WARN, "WiFi lost"},
    {0, EV_ALERT, "Download failed: Averyveryverylongnamewithoutanybreaksinit.x264"},
    {0, EV_INFO, "Started (power on), fw 0123abcd"},
    {0, EV_OK, "Timer complete: 25:00"},
    {0, EV_OK, "Proxmox back online"},
};
constexpr int EXAMPLE_COUNT = sizeof(EXAMPLES) / sizeof(EXAMPLES[0]);

int shownCount() {
  return preview ? EXAMPLE_COUNT : eventLogCount();
}

bool shownEvent(int newestFirst, EventEntry& out) {
  if (!preview) return eventLogGet(newestFirst, out);
  if (newestFirst >= EXAMPLE_COUNT) return false;
  out = EXAMPLES[newestFirst];
  return true;
}

// How many characters go on the next line: up to the last space that fits. A
// word too long for a line of its own (a file name) starts right away and is
// split after a '_', '-', '.' or '/' if it has one.
int lineLength(const String& rest) {
  int fits = 0, space = 0, mark = 0;
  for (int i = 1; i <= (int)rest.length(); i++) {
    if (measureText(*gfx, rest.substring(0, i), TEXT_BODY) > TEXT_W) break;
    fits = i;
    if (rest[i - 1] == ' ') space = i;
    else if (strchr("_-./", rest[i - 1])) mark = i;
  }
  if (fits == (int)rest.length()) return fits;
  if (space) {
    int end = rest.indexOf(' ', space);
    String word = end < 0 ? rest.substring(space) : rest.substring(space, end);
    if (mark < space || measureText(*gfx, word, TEXT_BODY) <= TEXT_W) return space;
  }
  return mark ? mark : max(fits, 1);
}

// Draws an event's text (or only measures it) and returns the number of lines.
int eventText(const char* text, int y, bool draw) {
  String rest = text;
  int lines = 0;
  while (rest.length()) {
    int n = lineLength(rest);
    if (draw) drawText(*gfx, rest.substring(0, n), TEXT_X, y + lines * LINE_H, TEXT_BODY);
    rest = rest.substring(n);
    rest.trim();
    lines++;
  }
  return max(lines, 1);
}

int entryHeight(const EventEntry& e) {
  return eventText(e.text, 0, false) * LINE_H + ENTRY_GAP;
}

// The start of the page that ends just before event `end`.
int previousPage(int end) {
  int start = end, used = 0;
  EventEntry e;
  while (start > 0 && shownEvent(start - 1, e)) {
    used += entryHeight(e);
    if (used > EVENTS_H && start < end) break;
    start--;
  }
  return start;
}

uint16_t kindColor(uint8_t kind) {
  switch (kind) {
    case EV_OK:    return COL_ACCENT;
    case EV_WARN:  return COL_YELLOW;
    case EV_ALERT: return COL_RED;
    default:       return COL_DIM;
  }
}

// "21:47" today, "Mon" this week, "05.11" before that, "boot" without a clock.
String whenText(uint32_t t) {
  if (!t) return "boot";
  time_t now = time(nullptr), tt = t;
  struct tm tmNow, tmT;
  localtime_r(&now, &tmNow);
  localtime_r(&tt, &tmT);
  char buf[8];
  if (tmNow.tm_yday == tmT.tm_yday && tmNow.tm_year == tmT.tm_year) {
    return formatClockParts(tmT, false).substring(0, 5);
  }
  if (now - tt < 6 * 86400L) {
    strftime(buf, sizeof(buf), "%a", &tmT);
  } else {
    strftime(buf, sizeof(buf), useUsRegionFormat() ? "%m/%d" : "%d.%m", &tmT);
  }
  return String(buf);
}

void drawLogCard() {
  drawCard(8, CARD_Y, 224, CARD_H);
  int count = shownCount();
  pageShown = 0;
  gfx->setTextDatum(TL_DATUM);
  if (count == 0) {
    gfx->setTextColor(COL_DIM, COL_PANEL);
    drawText(*gfx, "No events yet", 18, CARD_Y + 14, TEXT_BODY);
    return;
  }
  pageOffset = constrain(pageOffset, 0, count - 1);
  int y = CARD_Y + 8;
  const int bottom = y + EVENTS_H;
  EventEntry e;
  while (shownEvent(pageOffset + pageShown, e)) {
    int h = entryHeight(e);
    if (pageShown && y + h - ENTRY_GAP > bottom) break;
    gfx->setTextDatum(TL_DATUM);
    gfx->setTextColor(COL_DIM, COL_PANEL);
    drawText(*gfx, whenText(e.time), 18, y + 3, TEXT_CAPTION);
    gfx->fillCircle(62, y + 9, 3, kindColor(e.kind));
    gfx->setTextColor(e.kind == EV_INFO ? COL_DIM : COL_TEXT, COL_PANEL);
    eventText(e.text, y, true);
    y += h;
    pageShown++;
  }
  // Paging hint along the bottom.
  int last = pageOffset + pageShown;
  String hint = String(pageOffset + 1) + "-" + last + " of " + count;
  if (pageShown < count) hint += "  /  tap top or bottom half";
  gfx->setTextColor(COL_DIM, COL_PANEL);
  gfx->setTextDatum(TC_DATUM);
  drawText(*gfx, hint, SCREEN_W / 2, CARD_Y + CARD_H - 20, TEXT_CAPTION);
  gfx->setTextDatum(TL_DATUM);
}

}  // namespace

void eventLogBegin() {
  logMutex = xSemaphoreCreateMutex();
  openStore();
  esp_reset_reason_t reason = esp_reset_reason();
  // RTC memory can't be trusted after a power cut, not even when it looks fine.
  bool powerLost = reason == ESP_RST_POWERON || reason == ESP_RST_BROWNOUT;
  bool rtcOk = saved.magic == LOG_MAGIC && rangesOk();
  if ((powerLost || !rtcOk) && !loadFromFlash() && !(saved.magic == LOG_MAGIC && rangesOk())) {
    memset(&saved, 0, sizeof(saved));
    saved.magic = LOG_MAGIC;
  }
  // Text from a half-written entry (a crash mid-write) is cut off safely.
  for (EventEntry& e : saved.entries) e.text[EVENT_TEXT_LEN - 1] = 0;
  logEvent(reason == ESP_RST_PANIC || reason == ESP_RST_BROWNOUT || reason == ESP_RST_INT_WDT ||
                   reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT
               ? EV_ALERT : EV_INFO,
           "Started (%s), fw %.8s", resetReasonText(reason), firmwareImageId().c_str());
}

void eventLogHousekeeping() {
  time_t now = time(nullptr);
  if (timesMissing && now > CLOCK_SET) fillInTimes(now);
  if (unsaved && store && millis() - unsavedSinceMs >= SAVE_DELAY_MS) saveToFlash();
}

void logEvent(EventKind kind, const char* fmt, ...) {
  char text[EVENT_TEXT_LEN];
  va_list args;
  va_start(args, fmt);
  vsnprintf(text, sizeof(text), fmt, args);
  va_end(args);
  time_t now = time(nullptr);
  if (logMutex) xSemaphoreTake(logMutex, portMAX_DELAY);
  EventEntry& e = saved.entries[saved.head];
  e.time = now > CLOCK_SET ? (uint32_t)now : 0;
  if (!e.time) timesMissing = true;
  loggedAtSec[saved.head] = millis() / 1000UL;
  if (eventsThisBoot < EVENT_LOG_SIZE) eventsThisBoot++;
  e.kind = kind;
  strlcpy(e.text, text, sizeof(e.text));
  saved.head = (saved.head + 1) % EVENT_LOG_SIZE;
  if (saved.count < EVENT_LOG_SIZE) saved.count++;
  version = version + 1;
  eventsAdded = eventsAdded + 1;
  markUnsaved();
  if (logMutex) xSemaphoreGive(logMutex);
}

int eventLogCount() {
  return saved.count;
}

bool eventLogGet(int newestFirst, EventEntry& out) {
  if (newestFirst < 0 || newestFirst >= saved.count) return false;
  if (logMutex) xSemaphoreTake(logMutex, portMAX_DELAY);
  int idx = (saved.head - 1 - newestFirst + 2 * EVENT_LOG_SIZE) % EVENT_LOG_SIZE;
  out = saved.entries[idx];
  if (logMutex) xSemaphoreGive(logMutex);
  return true;
}

uint32_t eventLogSaves() {
  return lastSeq;
}

void eventLogPreview(bool on) {
  preview = on;
}

void drawLogPageFull() {
  drawBackground();
  drawTopBar("Event log");
  drawNavBar();
  pageOffset = 0;
  drawnVersion = version;
  drawnAdded = eventsAdded;
  drawLogCard();
  drawnOffset = pageOffset;
  drawnMinute = millis() / 60000UL;
  pageDirty = false;
  lastDrawnPage = PAGE_LOG;
}

// Redraws when there is a new event, the page changed, or (for "today" vs
// "Mon") once a minute.
void updateLogDynamic() {
  uint32_t minute = millis() / 60000UL;
  if (version == drawnVersion && pageOffset == drawnOffset && minute == drawnMinute) return;
  uint32_t added = eventsAdded;
  drawnVersion = version;
  if (pageOffset > 0) pageOffset += (int)(added - drawnAdded);  // keep the same events in view
  drawnAdded = added;
  drawLogCard();
  drawnOffset = pageOffset;
  drawnMinute = minute;
}

// Top half of the card: newer events; bottom half: older.
bool handleLogTouch(int x, int y) {
  (void)x;
  if (currentPage != PAGE_LOG || y < CARD_Y || y >= CARD_Y + CARD_H) return false;
  int count = eventLogCount();
  if (y < CARD_Y + CARD_H / 2) pageOffset = previousPage(pageOffset);
  else if (pageOffset + pageShown < count) pageOffset += pageShown;
  return true;
}
