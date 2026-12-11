// The start-up screen: a terminal-style log of each boot step, then a grid of
// the configured services, each lit up as it first reports in. Drawn through
// gfx (the screen) so /api/screen?overlay=boot can show it with sample data.
#include "app.h"

namespace {

struct Step {
  const char* name;
  BootState state;
  String detail;
};

constexpr int MAX_STEPS = 6;
Step steps[MAX_STEPS];
int stepCount = 0;

constexpr int LOG_Y = 76;     // first log line
constexpr int LOG_STEP = 19;  // line height
constexpr int TAG_W = 44;     // "[ OK ]"

uint16_t stateColor(BootState s) {
  switch (s) {
    case BOOT_OK:   return COL_ACCENT;
    case BOOT_FAIL: return COL_RED;
    case BOOT_OFF:  return COL_DIM;
    default:        return COL_YELLOW;
  }
}

// "[ OK ]": the brackets dim, the word in the state's colour.
void drawTag(int x, int y, BootState s) {
  const char* word = s == BOOT_OK ? "OK" : s == BOOT_FAIL ? "FAIL" : s == BOOT_OFF ? "OFF" : "..";
  gfx->fillRect(x, y, TAG_W, LOG_STEP - 2, COL_BG);
  gfx->setTextColor(COL_DIM, COL_BG);
  gfx->setTextDatum(TL_DATUM);
  drawText(*gfx, "[", x, y, TEXT_BODY);
  gfx->setTextDatum(TR_DATUM);
  drawText(*gfx, "]", x + TAG_W - 4, y, TEXT_BODY);
  gfx->setTextDatum(TC_DATUM);
  gfx->setTextColor(stateColor(s), COL_BG);
  drawText(*gfx, word, x + TAG_W / 2 - 2, y, TEXT_BODY);
  gfx->setTextDatum(TL_DATUM);
}

void drawStep(int i) {
  const Step& s = steps[i];
  int y = LOG_Y + i * LOG_STEP;
  gfx->fillRect(0, y, SCREEN_W, LOG_STEP - 2, COL_BG);
  drawTag(12, y, s.state);
  gfx->setTextDatum(TL_DATUM);
  gfx->setTextColor(s.state == BOOT_WAIT ? COL_DIM : COL_TEXT, COL_BG);
  const int nameX = 12 + TAG_W + 4;
  drawText(*gfx, s.name, nameX, y, TEXT_BODY);
  if (s.detail.length()) {
    // The detail gets what the name leaves, right-aligned.
    int room = SCREEN_W - 12 - (nameX + measureText(*gfx, s.name, TEXT_BODY) + 10);
    gfx->setTextDatum(TR_DATUM);
    gfx->setTextColor(COL_DIM, COL_BG);
    drawText(*gfx, fitText(*gfx, s.detail, TEXT_CAPTION, room), SCREEN_W - 12, y + 4, TEXT_CAPTION);
    gfx->setTextDatum(TL_DATUM);
  }
}

void drawHeader() {
  gfx->fillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  gfx->setTextDatum(TL_DATUM);
  gfx->setTextColor(COL_ACCENT, COL_BG);
  drawLogo(12, 9);
  drawText(*gfx, "GHOSTLIGHT", 12 + LOGO_SIZE + 10, 17, TEXT_VALUE);
  gfx->fillRect(12, 50, 36, 2, COL_ACCENT);
  gfx->drawFastHLine(52, 50, SCREEN_W - 64, COL_STROKE);
  gfx->setTextColor(COL_DIM, COL_BG);
  drawText(*gfx, "// boot sequence", 12, 56, TEXT_CAPTION);
  gfx->setTextDatum(TR_DATUM);
  drawText(*gfx, "fw " + firmwareImageId().substring(0, 8), SCREEN_W - 12, 56, TEXT_CAPTION);
  gfx->setTextDatum(TL_DATUM);
}

// ---------------------------------------------------------------- services
enum ServiceId {
  SERVICE_WEATHER, SERVICE_KP, SERVICE_PRINTER, SERVICE_SERVER, SERVICE_BLOCKER, SERVICE_DISKS, SERVICE_DOWNLOADS,
  SERVICE_AGILE
};
struct Service {
  ServiceId id;
  const char* name;
  BootState state;
};

constexpr int MAX_SERVICES = 8;
Service services[MAX_SERVICES];
int serviceCount = 0;

BootState stateFrom(bool hasData, const char* problem) {
  return hasData ? BOOT_OK : problem[0] ? BOOT_FAIL : BOOT_WAIT;
}

// Where a service stands: OK once it has data, FAIL once it reported a problem.
BootState serviceState(int i) {
  switch (services[i].id) {
    case SERVICE_WEATHER: return stateFrom(!isnan(tempC), "");
    case SERVICE_KP:      return stateFrom(!isnan(kpIndex), "");
    case SERVICE_PRINTER: {
      PrinterStatus p = printerSnapshot();
      return stateFrom(p.connected && p.hasData, p.problem);
    }
    case SERVICE_SERVER: {
      PveStatus p = pveSnapshot();
      return stateFrom(p.hasData, p.problem);
    }
    case SERVICE_BLOCKER: {
      PiholeStatus p = piholeSnapshot();
      return stateFrom(p.hasData, p.problem);
    }
    case SERVICE_DISKS: {
      DiskStatus d = diskSnapshot();
      return stateFrom(d.hasData, d.problem);
    }
    case SERVICE_DOWNLOADS: {
      DownloadsStatus d = downloadsSnapshot();
      return stateFrom(d.hasData, d.problem);
    }
    case SERVICE_AGILE: {
      AgileSummary a = agileSummary();
      return stateFrom(a.ok && a.count > 0, a.problem);
    }
  }
  return BOOT_WAIT;
}

int servicesTop() {
  return LOG_Y + stepCount * LOG_STEP + 8;
}

// One cell of the two-column grid: a small square in the state's colour and the name.
void drawService(int i) {
  const int colW = (SCREEN_W - 24) / 2, rowH = 18;
  int x = 12 + (i % 2) * colW, y = servicesTop() + 16 + (i / 2) * rowH;
  gfx->fillRect(x, y, colW, rowH - 2, COL_BG);
  BootState s = services[i].state;
  if (s == BOOT_WAIT) gfx->drawRect(x, y + 5, 7, 7, COL_YELLOW);
  else gfx->fillRect(x, y + 5, 7, 7, stateColor(s));
  gfx->setTextDatum(TL_DATUM);
  gfx->setTextColor(s == BOOT_OK ? COL_TEXT : COL_DIM, COL_BG);
  drawText(*gfx, services[i].name, x + 13, y, TEXT_BODY);
}

void addService(ServiceId id, const char* name, bool configured) {
  if (!configured || serviceCount >= MAX_SERVICES) return;
  services[serviceCount++] = {id, name, BOOT_WAIT};
}

}  // namespace

// The boot screen with made-up progress, for /api/screen?overlay=boot.
void bootScreenPreview() {
  stepCount = 0;
  drawHeader();
  const char* names[5] = {"Display", "Touch", "WiFi", "Time", "Web UI"};
  const char* details[5] = {"240x320", "XPT2046", "192.168.1.44", "21:47", "ghostlight.local"};
  for (int i = 0; i < 5; i++) {
    steps[stepCount] = {names[i], BOOT_OK, details[i]};
    drawStep(stepCount++);
  }
  const char* serviceNames[6] = {"Weather", "Kp index", "Printer", "Proxmox", "Pi-hole", "Octopus"};
  const BootState states[6] = {BOOT_OK, BOOT_OK, BOOT_FAIL, BOOT_OK, BOOT_WAIT, BOOT_WAIT};
  serviceCount = 0;
  for (int i = 0; i < 6; i++) services[serviceCount++] = {SERVICE_WEATHER, serviceNames[i], states[i]};
  gfx->setTextColor(COL_DIM, COL_BG);
  drawText(*gfx, "// services", 12, servicesTop(), TEXT_CAPTION);
  for (int i = 0; i < serviceCount; i++) drawService(i);
  gfx->setTextDatum(TC_DATUM);
  drawText(*gfx, "Tap to skip", SCREEN_W / 2, SCREEN_H - 22, TEXT_CAPTION);
  gfx->setTextDatum(TL_DATUM);
}

void bootScreenBegin() {
  stepCount = 0;
  drawHeader();
}

int bootStep(const char* name) {
  if (stepCount >= MAX_STEPS) return MAX_STEPS - 1;
  steps[stepCount] = {name, BOOT_WAIT, ""};
  drawStep(stepCount);
  return stepCount++;
}

void bootStepDone(int index, BootState state, const String& detail) {
  if (index < 0 || index >= stepCount) return;
  steps[index].state = state;
  steps[index].detail = detail;
  drawStep(index);
}

void bootScreenRedraw() {
  drawHeader();
  for (int i = 0; i < stepCount; i++) drawStep(i);
}

// Lists the configured services and waits until each has reported in (or
// failed), for at most maxWaitMs; a tap skips the wait.
void bootWaitForServices(unsigned long maxWaitMs) {
  IntegrationConfig cfg = integrationsSnapshot();
  serviceCount = 0;
  addService(SERVICE_WEATHER, "Weather", true);
  addService(SERVICE_KP, "Kp index", true);
  addService(SERVICE_PRINTER, "Printer", cfg.printerHost[0]);
  addService(SERVICE_SERVER, serverServiceName(cfg.serverKind), cfg.serverHost[0]);
  addService(SERVICE_BLOCKER, blockerServiceName(cfg.blockerKind), cfg.blockerHost[0]);
  addService(SERVICE_DISKS, "Scrutiny", cfg.scrutinyHost[0]);
  addService(SERVICE_DOWNLOADS, downloadsServiceName(cfg.downloadsKind),
             cfg.downloadsHost[0] && (cfg.downloadsKind != DOWNLOADS_SABNZBD || cfg.downloadsSecret[0]));
  addService(SERVICE_AGILE, "Octopus", cfg.agileRegion[0]);

  int top = servicesTop();
  gfx->setTextDatum(TL_DATUM);
  gfx->setTextColor(COL_DIM, COL_BG);
  drawText(*gfx, "// services", 12, top, TEXT_CAPTION);
  for (int i = 0; i < serviceCount; i++) drawService(i);
  gfx->setTextDatum(TC_DATUM);
  drawText(*gfx, "Tap to skip", SCREEN_W / 2, SCREEN_H - 22, TEXT_CAPTION);
  gfx->setTextDatum(TL_DATUM);

  unsigned long start = millis();
  while (millis() - start < maxWaitMs) {
    bool pending = false;
    for (int i = 0; i < serviceCount; i++) {
      BootState s = serviceState(i);
      if (s != services[i].state) {
        services[i].state = s;
        drawService(i);
      }
      pending = pending || s == BOOT_WAIT;
    }
    int tx, ty;
    if (!pending || touchNewPress(tx, ty)) break;
    delay(100);
  }
  gfx->fillRect(0, SCREEN_H - 24, SCREEN_W, 20, COL_BG);
  gfx->setTextDatum(TC_DATUM);
  gfx->setTextColor(COL_ACCENT, COL_BG);
  drawText(*gfx, "Ready", SCREEN_W / 2, SCREEN_H - 22, TEXT_CAPTION);
  gfx->setTextDatum(TL_DATUM);
  delay(400);
}
