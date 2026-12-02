// Event log (see event_log.h).
#include "app.h"
#include <esp_system.h>
#include <stdarg.h>

namespace {

constexpr uint32_t LOG_MAGIC = 0xDB10C0DE;

// RTC_NOINIT: not cleared by a restart, so the log outlives a firmware update
// or a crash. After a power cut it holds garbage, which the magic number and
// the range checks catch.
struct SavedLog {
  uint32_t magic;
  uint16_t head;   // next slot to write
  uint16_t count;
  EventEntry entries[EVENT_LOG_SIZE];
};
RTC_NOINIT_ATTR SavedLog saved;

SemaphoreHandle_t logMutex = nullptr;
volatile uint32_t version = 1;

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
uint32_t drawnVersion = 0;
int drawnOffset = -1;
uint32_t drawnMinute = 0;

constexpr int CARD_Y = PAGE_ROW1_Y;
constexpr int CARD_H = SCREEN_H - NAV_H - 8 - CARD_Y;
constexpr int ROW_H = 18;
constexpr int ROWS = (CARD_H - 30) / ROW_H;  // the last line is the paging hint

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
  int count = eventLogCount();
  gfx->setTextDatum(TL_DATUM);
  if (count == 0) {
    gfx->setTextColor(COL_DIM, COL_PANEL);
    drawText(*gfx, "No events yet", 18, CARD_Y + 14, TEXT_BODY);
    return;
  }
  pageOffset = constrain(pageOffset, 0, max(0, count - 1) / ROWS * ROWS);
  for (int row = 0; row < ROWS; row++) {
    EventEntry e;
    if (!eventLogGet(pageOffset + row, e)) break;
    int y = CARD_Y + 8 + row * ROW_H;
    gfx->setTextDatum(TL_DATUM);
    gfx->setTextColor(COL_DIM, COL_PANEL);
    drawText(*gfx, whenText(e.time), 18, y + 3, TEXT_CAPTION);
    gfx->fillCircle(62, y + 9, 3, kindColor(e.kind));
    gfx->setTextColor(e.kind == EV_INFO ? COL_DIM : COL_TEXT, COL_PANEL);
    drawText(*gfx, fitText(*gfx, e.text, TEXT_BODY, 222 - 72), 72, y, TEXT_BODY);
  }
  // Paging hint along the bottom.
  int last = min(count, pageOffset + ROWS);
  String hint = String(pageOffset + 1) + "-" + last + " of " + count;
  if (count > ROWS) hint += "  /  tap top or bottom half";
  gfx->setTextColor(COL_DIM, COL_PANEL);
  gfx->setTextDatum(TC_DATUM);
  drawText(*gfx, hint, SCREEN_W / 2, CARD_Y + CARD_H - 20, TEXT_CAPTION);
  gfx->setTextDatum(TL_DATUM);
}

}  // namespace

void eventLogBegin() {
  logMutex = xSemaphoreCreateMutex();
  if (saved.magic != LOG_MAGIC || saved.head >= EVENT_LOG_SIZE || saved.count > EVENT_LOG_SIZE) {
    memset(&saved, 0, sizeof(saved));
    saved.magic = LOG_MAGIC;
  }
  // Text from a half-written entry (a crash mid-write) is cut off safely.
  for (EventEntry& e : saved.entries) e.text[EVENT_TEXT_LEN - 1] = 0;
  esp_reset_reason_t reason = esp_reset_reason();
  logEvent(reason == ESP_RST_PANIC || reason == ESP_RST_BROWNOUT || reason == ESP_RST_INT_WDT ||
                   reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT
               ? EV_ALERT : EV_INFO,
           "Started (%s), fw %.8s", resetReasonText(reason), firmwareImageId().c_str());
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
  e.time = now > 1700000000 ? (uint32_t)now : 0;
  e.kind = kind;
  strlcpy(e.text, text, sizeof(e.text));
  saved.head = (saved.head + 1) % EVENT_LOG_SIZE;
  if (saved.count < EVENT_LOG_SIZE) saved.count++;
  version++;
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

uint32_t eventLogVersion() {
  return version;
}

void drawLogPageFull() {
  drawBackground();
  drawTopBar("Event log");
  drawNavBar();
  pageOffset = 0;
  drawLogCard();
  drawnVersion = version;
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
  if (version != drawnVersion && pageOffset > 0) pageOffset += (int)(version - drawnVersion);  // keep the same events in view
  drawLogCard();
  drawnVersion = version;
  drawnOffset = pageOffset;
  drawnMinute = minute;
}

// Top half of the card: newer events; bottom half: older.
bool handleLogTouch(int x, int y) {
  (void)x;
  if (currentPage != PAGE_LOG || y < CARD_Y || y >= CARD_Y + CARD_H) return false;
  int count = eventLogCount();
  if (y < CARD_Y + CARD_H / 2) pageOffset = max(0, pageOffset - ROWS);
  else if (pageOffset + ROWS < count) pageOffset += ROWS;
  return true;
}
