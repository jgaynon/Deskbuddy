// Home widgets for other devices: the 3D printer and Proxmox VE.
#include "app.h"

namespace {

String durationText(int minutes) {
  if (minutes >= 60) return String(minutes / 60) + "h " + String(minutes % 60) + "m";
  return String(minutes) + "m";
}

String bytesText(double bytes) {
  const char* units[] = {"B", "KB", "MB", "GB", "TB", "PB"};
  int unit = 0;
  while (bytes >= 1000.0 && unit < 5) {
    bytes /= 1024.0;
    unit++;
  }
  char buf[16];
  snprintf(buf, sizeof(buf), bytes < 10 ? "%.1f %s" : "%.0f %s", bytes, units[unit]);
  return String(buf);
}

// "5.3/7.1 TB" when both are in the same unit, else "800 GB/1.2 TB".
String usedOfTotalText(double used, double total) {
  String u = bytesText(used), t = bytesText(total);
  int us = u.lastIndexOf(' '), ts = t.lastIndexOf(' ');
  if (us > 0 && ts > 0 && u.substring(us) == t.substring(ts)) return u.substring(0, us) + "/" + t;
  return u + "/" + t;
}

String uptimeShort(uint32_t seconds) {
  if (seconds >= 86400) return "up " + String(seconds / 86400) + "d";
  if (seconds >= 3600) return "up " + String(seconds / 3600) + "h";
  return "up " + String(seconds / 60) + "m";
}

// Shortens text with ".." until it fits in maxW pixels.
String fitText(TFT_eSprite& spr, const String& text, int font, int maxW) {
  if (spr.textWidth(text, font) <= maxW) return text;
  String cut = text;
  while (cut.length() > 1 && spr.textWidth(cut + "..", font) > maxW) cut.remove(cut.length() - 1);
  return cut + "..";
}

// The big value: font 4 when it fits, otherwise the smaller font 2.
// Returns the width it used.
int drawBigValue(TFT_eSprite& spr, const String& text, int x, int y, int maxW, uint16_t color) {
  spr.setTextColor(color, COL_PANEL);
  int w4 = spr.textWidth(text, 4);
  if (w4 <= maxW) {
    spr.drawString(text, x, y, 4);
    return w4;
  }
  String fitted = fitText(spr, text, 2, maxW);
  spr.drawString(fitted, x, y + 5, 2);
  return spr.textWidth(fitted, 2);
}

// A card for "not set up" / "offline" states.
void drawNoticeCard(int x, int y, int w, int h, const char* label, const String& big, const String& detail,
                    uint16_t bigColor) {
  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString(label, 10, 8, 2);
  drawBigValue(sprSmall, big, 10, 27, w - 20, bigColor);
  sprSmall.setTextColor(COL_ACCENT, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, detail, 1, w - 20), 10, 55, 1);
  pushSpriteAndDelete(sprSmall, x, y);
}

bool unchanged(const String& key, uint32_t& cache, bool force) {
  uint32_t hash = textHash(key + "|" + String(COL_PANEL) + "|" + String(COL_TEXT) + "|" + String(COL_ACCENT));
  if (!force && hash == cache) return true;
  cache = hash;
  return false;
}

}  // namespace

// =========================================================
// 3D PRINTER
// =========================================================
// A print shown by /api/widget?type=printerwide&demo=1, so the printing
// layout can be checked while the printer is idle.
static PrinterStatus demoPrinterStatus() {
  PrinterStatus p = {};
  p.configured = p.connected = p.hasData = true;
  strlcpy(p.state, "RUNNING", sizeof(p.state));
  p.percent = 42;
  p.remainingMin = 83;
  p.layer = 57;
  p.totalLayers = 136;
  p.nozzleC = 220;
  p.bedC = 65;
  return p;
}

bool printerDemo = false;

void drawPrinterWidget(int x, int y, int w, int h, uint32_t& cache, bool force, bool wide) {
  PrinterStatus p = printerDemo ? demoPrinterStatus() : printerSnapshot();
  bool online = p.connected && p.hasData;
  bool active = online && printerJobActive(p.state);

  String big, detail, detail2, layers;
  uint16_t bigColor = COL_TEXT;
  float progress = -1;
  String nozzle = online ? formatDisplayTemp(p.nozzleC) : "";
  String bed = online ? formatDisplayTemp(p.bedC) : "";

  if (!p.configured) {
    big = "Not set up";
    detail = "See web page";
    bigColor = COL_DIM;
  } else if (!p.connected) {
    big = "Offline";
    detail = p.problem[0] ? p.problem : "Connecting...";
    bigColor = COL_DIM;
  } else if (!p.hasData) {
    big = "Connecting";
    bigColor = COL_DIM;
  } else if (active) {
    big = String(p.percent) + "%";
    progress = p.percent;
    bool paused = strcmp(p.state, "PAUSE") == 0;
    if (paused) detail = "Paused";
    else if (p.remainingMin > 0) detail = durationText(p.remainingMin) + " left";
    else detail = printerStateLabel(p.state);
    if (wide) {
      // The finish time follows the clock format setting.
      if (!paused && p.remainingMin > 0) {
        detail2 = "Ends " + formatMinuteOfDay((minutesNowLocal() + p.remainingMin) % 1440);
      }
      if (p.totalLayers > 0) layers = String(p.layer) + "/" + String(p.totalLayers);
    }
  } else {
    big = printerStateLabel(p.state);
    if (strcmp(p.state, "FINISH") == 0) bigColor = COL_GREEN;
    if (strcmp(p.state, "FAILED") == 0) bigColor = COL_RED;
    if (!wide) detail = "N " + nozzle + "  B " + bed;
  }
  if (!wide && active) detail2 = "";

  String key = String(wide) + "|" + big + "|" + detail + "|" + detail2 + "|" + layers + "|" + nozzle + "|" + bed + "|" +
               String(bigColor) + "|" + String(progress, 0) + "|" + String(active);
  if (unchanged(key, cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString("Printer", 10, 8, 2);

  if (!wide) {
    drawBigValue(sprSmall, big, 10, 27, w - 20, bigColor);
    sprSmall.setTextColor(COL_ACCENT, COL_PANEL);
    sprSmall.drawString(fitText(sprSmall, detail, 1, w - 20), 10, 53, 1);
    if (progress >= 0) drawUsageBar(sprSmall, 10, 63, w - 20, 3, progress, COL_ACCENT);
    pushSpriteAndDelete(sprSmall, x, y);
    return;
  }

  int bigW = drawBigValue(sprSmall, big, 10, 27, 110, bigColor);

  if (active) {
    // Temperatures in the top corner, time left and finish time next to the
    // percentage, the layer as a column on the right, and a progress bar.
    sprSmall.setTextDatum(TR_DATUM);
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    sprSmall.drawString("N " + nozzle + "  B " + bed, w - 10, 11, 1);
    int layersW = 0;
    if (layers.length()) {
      layersW = max(sprSmall.textWidth(layers, 2), sprSmall.textWidth("Layer", 1));
      sprSmall.drawString("Layer", w - 10, 27, 1);
      sprSmall.setTextColor(COL_TEXT, COL_PANEL);
      sprSmall.drawString(layers, w - 10, 38, 2);
    }
    int textX = 10 + bigW + 14;
    int textW = w - 10 - (layersW ? layersW + 10 : 0) - textX;
    // "1h 23m left", or just "1h 23m" when that doesn't fit.
    if (sprSmall.textWidth(detail, 2) > textW && detail.endsWith(" left")) detail.remove(detail.length() - 5);
    sprSmall.setTextDatum(TL_DATUM);
    sprSmall.setTextColor(COL_TEXT, COL_PANEL);
    sprSmall.drawString(fitText(sprSmall, detail, 2, textW), textX, 26, 2);
    sprSmall.setTextColor(COL_ACCENT, COL_PANEL);
    sprSmall.drawString(fitText(sprSmall, detail2, 1, textW), textX, 45, 1);
    drawUsageBar(sprSmall, 10, 59, w - 20, 5, progress, COL_ACCENT);
  } else if (online) {
    // Idle, done or failed: nozzle and bed temperatures as two columns.
    const char* labels[2] = {"Nozzle", "Bed"};
    String values[2] = {nozzle, bed};
    const int colW = 58;
    for (int i = 0; i < 2; i++) {
      int right = w - 10 - (1 - i) * colW;
      sprSmall.setTextDatum(TR_DATUM);
      sprSmall.setTextColor(COL_DIM, COL_PANEL);
      sprSmall.drawString(labels[i], right, 27, 1);
      sprSmall.setTextColor(COL_TEXT, COL_PANEL);
      sprSmall.drawString(values[i], right, 38, 2);
    }
  } else if (detail.length()) {
    sprSmall.setTextDatum(TR_DATUM);
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    sprSmall.drawString(fitText(sprSmall, detail, 2, w - 30 - bigW), w - 10, 32, 2);
  }

  sprSmall.setTextDatum(TL_DATUM);
  pushSpriteAndDelete(sprSmall, x, y);
}

// =========================================================
// PROXMOX VE
// =========================================================
namespace {

// Returns true (after drawing a notice) when there is nothing to show yet.
bool drawPveNotice(int x, int y, int w, int h, const char* label, const PveStatus& s, uint32_t& cache, bool force) {
  if (s.configured && s.hasData) return false;
  String big = !s.configured ? "Not set up" : (s.problem[0] ? "Offline" : "Connecting");
  String detail = !s.configured ? "See web page" : String(s.problem);
  if (!unchanged(String("pvenotice|") + label + "|" + big + "|" + detail, cache, force)) {
    drawNoticeCard(x, y, w, h, label, big, detail, COL_DIM);
  }
  return true;
}

}  // namespace

// Node name and uptime, then CPU and RAM with bars.
void drawPveNodeWidget(int x, int y, int w, int h, uint32_t& cache, bool force) {
  PveStatus s = pveSnapshot();
  if (drawPveNotice(x, y, w, h, "Proxmox", s, cache, force)) return;

  float cpuPct = s.cpu * 100.0f;
  float memPct = s.memTotal > 0 ? (float)(s.memUsed / s.memTotal * 100.0) : -1;
  String corner = s.zfsProblem ? String("ZFS!") : s.ok ? uptimeShort(s.uptimeSec) : String("old");
  String key = String("pvenode|") + s.node + "|" + String(cpuPct, 0) + "|" + String(memPct, 0) + "|" + corner;
  if (unchanged(key, cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, s.node, 1, w - 60), 10, 5, 1);
  sprSmall.setTextDatum(TR_DATUM);
  sprSmall.setTextColor(s.ok && !s.zfsProblem ? COL_DIM : COL_RED, COL_PANEL);
  sprSmall.drawString(corner, w - 10, 5, 1);

  const char* names[2] = {"CPU", "RAM"};
  float values[2] = {cpuPct, memPct};
  for (int i = 0; i < 2; i++) {
    int rowY = 16 + i * 25;
    uint16_t color = s.ok ? usageBarColor(values[i]) : COL_DIM;
    sprSmall.setTextDatum(TL_DATUM);
    sprSmall.setTextColor(s.ok ? COL_TEXT : COL_DIM, COL_PANEL);
    sprSmall.drawString(names[i], 10, rowY, 2);
    sprSmall.setTextDatum(TR_DATUM);
    sprSmall.setTextColor(color, COL_PANEL);
    sprSmall.drawString(values[i] >= 0 ? String((int)lroundf(values[i])) + "%" : String("--"), w - 10, rowY, 2);
    drawUsageBar(sprSmall, 10, rowY + 17, w - 20, 4, values[i], color);
  }
  sprSmall.setTextDatum(TL_DATUM);
  pushSpriteAndDelete(sprSmall, x, y);
}

// Running VMs and containers out of all of them.
void drawPveGuestsWidget(int x, int y, int w, int h, uint32_t& cache, bool force) {
  PveStatus s = pveSnapshot();
  if (drawPveNotice(x, y, w, h, "Guests", s, cache, force)) return;

  int stopped = s.guestsTotal - s.guestsRunning;
  String value = String(s.guestsRunning) + "/" + String(s.guestsTotal);
  String detail = !s.ok ? String(s.problem) : (stopped > 0 ? String(stopped) + " stopped" : String("all running"));
  uint16_t detailColor = !s.ok ? COL_RED : (stopped > 0 ? COL_YELLOW : COL_GREEN);
  if (unchanged(String("pveguests|") + value + "|" + detail + "|" + String(detailColor), cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString("Guests", 10, 8, 2);
  sprSmall.setTextColor(s.ok ? COL_TEXT : COL_DIM, COL_PANEL);
  sprSmall.drawString(value, 10, 28, 4);
  sprSmall.setTextColor(detailColor, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, detail, 1, w - 20), 10, 55, 1);
  pushSpriteAndDelete(sprSmall, x, y);
}

// The storage chosen in the settings, or the fullest one.
void drawPveStorageWidget(int x, int y, int w, int h, uint32_t& cache, bool force) {
  PveStatus s = pveSnapshot();
  if (drawPveNotice(x, y, w, h, "Storage", s, cache, force)) return;

  float pct = s.storageTotal > 0 ? (float)(s.storageUsed / s.storageTotal * 100.0) : -1;
  String label = s.storage[0] ? String(s.storage) : String("Storage");
  String value = pct >= 0 ? String((int)lroundf(pct)) + "%" : String("--");
  String detail = pct >= 0 ? usedOfTotalText(s.storageUsed, s.storageTotal) : String("No storage");
  uint16_t color = s.ok && pct >= 0 ? usageBarColor(pct) : COL_DIM;
  if (unchanged(String("pvestorage|") + label + "|" + value + "|" + detail + "|" + String(color), cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, label, 2, w - 20), 10, 8, 2);
  sprSmall.setTextColor(color, COL_PANEL);
  sprSmall.drawString(value, 10, 26, 4);
  sprSmall.setTextColor(COL_ACCENT, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, detail, 1, w - 20), 10, 52, 1);
  if (pct >= 0) drawUsageBar(sprSmall, 10, 63, w - 20, 3, pct, color);
  pushSpriteAndDelete(sprSmall, x, y);
}

// Full width: the three fullest storages, each with a bar.
void drawPveStorageListWidget(int x, int y, int w, int h, uint32_t& cache, bool force) {
  PveStatus s = pveSnapshot();
  if (drawPveNotice(x, y, w, h, "Storage", s, cache, force)) return;

  const int rows = min(s.storageCount, 3);
  String key = String("pvestoragelist|") + String(s.ok);
  for (int i = 0; i < rows; i++) {
    key += String("|") + s.storages[i].name + "=" + String((int)lroundf(s.storages[i].used / s.storages[i].total * 100.0));
  }
  if (unchanged(key, cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  if (rows == 0) {
    sprSmall.setTextDatum(TL_DATUM);
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    sprSmall.drawString("Storage", 10, 8, 2);
    sprSmall.drawString("No storage", 10, 30, 2);
    pushSpriteAndDelete(sprSmall, x, y);
    return;
  }

  // Name | bar | percent. The bar takes whatever the longest name leaves.
  const int nameW = 92, pctW = 36;
  const int barX = 10 + nameW + 6, barW = w - 10 - pctW - 6 - barX;
  const int rowH = 20, top = (h - rows * rowH) / 2 + 2;
  for (int i = 0; i < rows; i++) {
    const PveStorage& st = s.storages[i];
    float pct = (float)(st.used / st.total * 100.0);
    uint16_t color = s.ok ? usageBarColor(pct) : COL_DIM;
    int rowY = top + i * rowH;
    sprSmall.setTextDatum(TL_DATUM);
    sprSmall.setTextColor(s.ok ? COL_TEXT : COL_DIM, COL_PANEL);
    sprSmall.drawString(fitText(sprSmall, st.name, 2, nameW), 10, rowY, 2);
    drawUsageBar(sprSmall, barX, rowY + 6, barW, 5, pct, color);
    sprSmall.setTextDatum(TR_DATUM);
    sprSmall.setTextColor(color, COL_PANEL);
    sprSmall.drawString(String((int)lroundf(pct)) + "%", w - 10, rowY, 2);
  }
  sprSmall.setTextDatum(TL_DATUM);
  pushSpriteAndDelete(sprSmall, x, y);
}

// =========================================================
// PC STATS
// =========================================================
// The PC's name and RAM on top, then CPU and GPU: temperature, load and a bar.
void drawPcWidget(int x, int y, int w, int h, uint32_t& cache, bool force) {
  const PcStats& p = pcStats;
  if (!pcStatsFresh()) {
    String big = p.hasData ? "Offline" : "No data";
    String detail = p.hasData ? String(p.name) : String("Start PC script");
    if (!unchanged(String("pcnotice|") + big + "|" + detail, cache, force)) {
      drawNoticeCard(x, y, w, h, "PC", big, detail, COL_DIM);
    }
    return;
  }

  String ram = isnan(p.ram) ? String("") : "RAM " + String((int)lroundf(p.ram)) + "%";
  const char* names[2] = {"CPU", "GPU"};
  float loads[2] = {p.cpu, p.gpu};
  float temps[2] = {p.cpuTemp, p.gpuTemp};
  String key = String("pc|") + p.name + "|" + ram;
  for (int i = 0; i < 2; i++) {
    key += "|" + (isnan(loads[i]) ? String("-") : String((int)lroundf(loads[i]))) + "," +
           (isnan(temps[i]) ? String("-") : formatDisplayTemp(temps[i]));
  }
  if (unchanged(key, cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, p.name, 1, w - 70), 10, 5, 1);
  sprSmall.setTextDatum(TR_DATUM);
  sprSmall.drawString(ram, w - 10, 5, 1);

  for (int i = 0; i < 2; i++) {
    int rowY = 16 + i * 25;
    float load = loads[i];
    uint16_t color = isnan(load) ? COL_DIM : usageBarColor(load);
    sprSmall.setTextDatum(TL_DATUM);
    sprSmall.setTextColor(COL_TEXT, COL_PANEL);
    sprSmall.drawString(names[i], 10, rowY, 2);
    if (!isnan(temps[i])) {
      sprSmall.setTextColor(COL_DIM, COL_PANEL);
      sprSmall.drawString(formatDisplayTemp(temps[i]), 10 + sprSmall.textWidth(names[i], 2) + 5, rowY + 5, 1);
    }
    sprSmall.setTextDatum(TR_DATUM);
    sprSmall.setTextColor(color, COL_PANEL);
    sprSmall.drawString(isnan(load) ? String("--") : String((int)lroundf(load)) + "%", w - 10, rowY, 2);
    drawUsageBar(sprSmall, 10, rowY + 17, w - 20, 4, isnan(load) ? -1 : load, color);
  }
  sprSmall.setTextDatum(TL_DATUM);
  pushSpriteAndDelete(sprSmall, x, y);
}

// =========================================================
// PI-HOLE
// =========================================================
String thousandsText(uint32_t n) {
  String digits = String(n);
  String out;
  int len = digits.length();
  for (int i = 0; i < len; i++) {
    if (i > 0 && (len - i) % 3 == 0) out += ',';
    out += digits[i];
  }
  return out;
}

String compactCount(uint32_t n) {
  if (n >= 1000000) return String(n / 1000000.0f, n >= 10000000 ? 0 : 1) + "M";
  if (n >= 1000) return String(n / 1000.0f, n >= 10000 ? 0 : 1) + "k";
  return String(n);
}

// % of queries blocked in the last 24 hours, how many, and a dot that is green
// while blocking is on and red when it is off.
void drawPiholeWidget(int x, int y, int w, int h, uint32_t& cache, bool force) {
  PiholeStatus s = piholeSnapshot();
  if (!s.configured || !s.hasData) {
    String big = !s.configured ? "Not set up" : (s.problem[0] ? "Offline" : "Connecting");
    String detail = !s.configured ? "See web page" : String(s.problem);
    if (!unchanged(String("phnotice|") + big + "|" + detail, cache, force)) {
      drawNoticeCard(x, y, w, h, "Pi-hole", big, detail, COL_DIM);
    }
    return;
  }

  String big = s.blocking ? String(s.percent, 1) + "%" : String("Off");
  String detail = !s.ok ? String(s.problem) : s.blocking ? thousandsText(s.blocked) + " blocked" : String("Blocking disabled");
  uint16_t bigColor = !s.ok ? COL_DIM : s.blocking ? COL_TEXT : COL_RED;
  uint16_t dot = !s.ok ? COL_DIM : s.blocking ? COL_GREEN : COL_RED;
  if (unchanged(String("pihole|") + big + "|" + detail + "|" + bigColor + "|" + dot, cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString("Pi-hole", 10, 8, 2);
  sprSmall.fillCircle(w - 15, 15, 4, dot);
  drawBigValue(sprSmall, big, 10, 27, w - 20, bigColor);
  sprSmall.setTextColor(!s.ok ? COL_RED : COL_ACCENT, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, detail, 1, w - 20), 10, 55, 1);
  pushSpriteAndDelete(sprSmall, x, y);
}

// =========================================================
// DISK HEALTH (SCRUTINY)
// =========================================================
// How many drives pass, which fail, and the hottest drive.
void drawDisksWidget(int x, int y, int w, int h, uint32_t& cache, bool force) {
  DiskStatus s = diskSnapshot();
  if (!s.configured || !s.hasData) {
    String big = !s.configured ? "Not set up" : (s.problem[0] ? "Offline" : "Connecting");
    String detail = !s.configured ? "See web page" : String(s.problem);
    if (!unchanged(String("disknotice|") + big + "|" + detail, cache, force)) {
      drawNoticeCard(x, y, w, h, "Disks", big, detail, COL_DIM);
    }
    return;
  }
  String big = s.failing ? String(s.failing) + " failing" : String(s.count) + " OK";
  String detail = s.failing ? String(s.failingNames)
                : s.hottestC >= 0 ? "Max " + formatDisplayTemp(s.hottestC) + " (" + s.hottestName + ")" : String("");
  if (!s.ok) detail = s.problem;
  uint16_t bigColor = !s.ok ? COL_DIM : s.failing ? COL_RED : COL_GREEN;
  uint16_t detailColor = !s.ok || s.failing ? COL_RED : COL_ACCENT;
  if (unchanged(String("disks|") + big + "|" + detail + "|" + bigColor, cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString("Disks", 10, 8, 2);
  drawBigValue(sprSmall, big, 10, 27, w - 20, bigColor);
  sprSmall.setTextColor(detailColor, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, detail, 1, w - 20), 10, 55, 1);
  pushSpriteAndDelete(sprSmall, x, y);
}

// =========================================================
// DOWNLOADS (SABNZBD)
// =========================================================
namespace {

// "12m", "1h 5m", "2d 3h"
String shortDuration(long seconds) {
  long m = seconds / 60;
  if (m < 60) return String(m) + "m";
  if (m < 24 * 60) return String(m / 60) + "h " + String(m % 60) + "m";
  return String(m / 1440) + "d " + String((m % 1440) / 60) + "h";
}

// 512 -> "512 MB", 48700 -> "48 GB", 2.3 million -> "2.2 TB".
String sizeText(float mb) {
  if (mb < 1024.0f) return String((int)mb) + " MB";
  float gb = mb / 1024.0f;
  if (gb < 10.0f) return String(gb, 1) + " GB";
  if (gb < 1024.0f) return String((int)gb) + " GB";
  return String(gb / 1024.0f, 1) + " TB";
}

}  // namespace

// The download speed (big); the number of jobs top right; a bar for the job
// downloading now; and the time left with the size left (or a low disk warning).
void drawDownloadsWidget(int x, int y, int w, int h, uint32_t& cache, bool force) {
  DownloadsStatus s = downloadsSnapshot();
  if (!s.configured || !s.hasData) {
    String big = !s.configured ? "Not set up" : (s.problem[0] ? "Offline" : "Connecting");
    String detail = !s.configured ? "See web page" : String(s.problem);
    if (!unchanged(String("dlnotice|") + big + "|" + detail, cache, force)) {
      drawNoticeCard(x, y, w, h, "Downloads", big, detail, COL_DIM);
    }
    return;
  }

  // The number and the unit separately, so the number can be big.
  String number, unit;
  uint16_t color = COL_TEXT;
  if (s.paused) {
    number = "Paused";
    color = COL_YELLOW;
  } else if (s.downBps < 1024) {
    number = "Idle";
    color = COL_DIM;
  } else if (s.downBps < 1024.0 * 1024.0) {
    number = String((int)(s.downBps / 1024.0));
    unit = "KB/s";
  } else {
    double mb = s.downBps / (1024.0 * 1024.0);
    number = String(mb, mb < 100 ? 1 : 0);
    unit = "MB/s";
  }
  // Bottom line: the time left on the left, and on the right the size left,
  // or the free space when the disk is nearly full.
  String left, right;
  uint16_t rightColor = COL_DIM;
  bool lowDisk = s.ok && s.diskFreeGb >= 0 && s.diskFreeGb < DOWNLOADS_LOW_DISK_GB;
  if (!s.ok) {
    left = s.problem;
  } else if (s.queued == 0) {
    left = "Queue empty";
  } else {
    if (!s.paused && s.secondsLeft > 0) left = shortDuration(s.secondsLeft);
    if (s.mbLeft > 0) right = sizeText(s.mbLeft);
    if (!left.length()) left = right.length() ? right + " left" : String(s.queued) + " queued";
    if (left.endsWith(" left")) right = "";
  }
  if (lowDisk) {
    right = sizeText(s.diskFreeGb * 1024.0f) + " free";
    rightColor = s.diskFreeGb < DOWNLOADS_LOW_DISK_GB / 4 ? COL_RED : COL_YELLOW;
  }
  // Drop the right-hand text if both don't fit (the time matters more).
  if (right.length() && tft.textWidth(left, 1) + 6 + tft.textWidth(right, 1) > w - 20) {
    if (lowDisk) left = "";  // a nearly full disk matters more still
    else right = "";
  }
  String count = s.ok && s.queued > 0 ? String(s.queued) : String("");
  int bar = s.ok && !s.paused ? s.jobPercent : -1;
  if (unchanged(String("dl|") + number + unit + "|" + left + "|" + right + "|" + rightColor + "|" + count + "|" +
                    bar + "|" + color + "|" + s.ok,
                cache, force)) {
    return;
  }

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString("Downloads", 10, 8, 2);
  if (count.length()) {  // jobs in the queue
    sprSmall.setTextDatum(TR_DATUM);
    sprSmall.setTextColor(COL_TEXT, COL_PANEL);
    sprSmall.drawString(count, w - 10, 8, 2);
    sprSmall.setTextDatum(TL_DATUM);
  }
  int numberW = drawBigValue(sprSmall, number, 10, 27, w - 20 - (unit.length() ? 34 : 0), s.ok ? color : COL_DIM);
  if (unit.length()) {
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    sprSmall.drawString(unit, 10 + numberW + 4, 35, 2);
  }
  if (bar >= 0) {  // the job downloading now
    int barW = w - 20;
    sprSmall.fillRect(10, 50, barW, 2, COL_STROKE);
    sprSmall.fillRect(10, 50, barW * bar / 100, 2, COL_ACCENT);
  }
  if (left.length()) {
    sprSmall.setTextColor(!s.ok ? COL_RED : COL_ACCENT, COL_PANEL);
    sprSmall.drawString(fitText(sprSmall, left, 1, w - 20), 10, 55, 1);
  }
  if (right.length()) {
    sprSmall.setTextDatum(TR_DATUM);
    sprSmall.setTextColor(rightColor, COL_PANEL);
    sprSmall.drawString(right, w - 10, 55, 1);
    sprSmall.setTextDatum(TL_DATUM);
  }
  pushSpriteAndDelete(sprSmall, x, y);
}
