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

// Splits text into two lines at a space so each fits in maxW pixels; the
// second line is shortened with ".." if the text is still too long.
void wrapTwoLines(TFT_eSprite& spr, const String& text, int font, int maxW, String& line1, String& line2) {
  line2 = "";
  if (spr.textWidth(text, font) <= maxW) {
    line1 = text;
    return;
  }
  int cut = -1;
  for (int i = text.indexOf(' '); i > 0; i = text.indexOf(' ', i + 1)) {
    if (spr.textWidth(text.substring(0, i), font) > maxW) break;
    cut = i;
  }
  if (cut < 0) {  // no space early enough: break mid-word
    cut = 1;
    while (cut < (int)text.length() && spr.textWidth(text.substring(0, cut + 1), font) <= maxW) cut++;
    line1 = text.substring(0, cut);
    line2 = text.substring(cut);
  } else {
    line1 = text.substring(0, cut);
    line2 = text.substring(cut + 1);
  }
  line2.trim();
  line2 = fitText(spr, line2, font, maxW);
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
void drawPrinterWidget(int x, int y, int w, int h, uint32_t& cache, bool force, bool wide) {
  PrinterStatus p = printerSnapshot();
  bool online = p.connected && p.hasData;
  bool active = online && printerJobActive(p.state);
  bool ended = online && (strcmp(p.state, "FINISH") == 0 || strcmp(p.state, "FAILED") == 0);

  String big, detail, detail2;
  String title = "Printer";
  String temps = online ? "N " + formatDisplayTemp(p.nozzleC) + "  B " + formatDisplayTemp(p.bedC) : "";
  uint16_t bigColor = COL_TEXT;
  float progress = -1;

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
    if (strcmp(p.state, "PAUSE") == 0) detail = "Paused";
    else if (p.remainingMin > 0) detail = durationText(p.remainingMin) + " left";
    else detail = printerStateLabel(p.state);
    if (p.totalLayers > 0) detail2 = "Layer " + String(p.layer) + "/" + String(p.totalLayers);
    if (wide && p.job[0]) title = p.job;
  } else {
    big = printerStateLabel(p.state);
    if (strcmp(p.state, "FINISH") == 0) bigColor = COL_GREEN;
    if (strcmp(p.state, "FAILED") == 0) bigColor = COL_RED;
    // The job name only fits on the full-width widget.
    detail = wide && ended && p.job[0] ? String(p.job) : temps;
  }

  String key = String(wide) + "|" + title + "|" + big + "|" + detail + "|" + detail2 + "|" + temps + "|" +
               String(bigColor) + "|" + String(progress, 0);
  if (unchanged(key, cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);

  if (!wide) {
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    sprSmall.drawString("Printer", 10, 8, 2);
    drawBigValue(sprSmall, big, 10, 27, w - 20, bigColor);
    sprSmall.setTextColor(COL_ACCENT, COL_PANEL);
    sprSmall.drawString(fitText(sprSmall, detail, 1, w - 20), 10, 53, 1);
    if (progress >= 0) drawUsageBar(sprSmall, 10, 63, w - 20, 3, progress, COL_ACCENT);
  } else {
    int cornerW = temps.length() ? sprSmall.textWidth(temps, 1) + 8 : 0;
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    sprSmall.drawString(fitText(sprSmall, title, 2, w - 20 - cornerW), 10, 8, 2);
    if (temps.length()) {
      sprSmall.setTextDatum(TR_DATUM);
      sprSmall.drawString(temps, w - 10, 11, 1);
      sprSmall.setTextDatum(TL_DATUM);
    }
    // The details start right after the big value, so long job names get
    // as much room as possible, and wrap onto a second line.
    int textX = 10 + drawBigValue(sprSmall, big, 10, 27, 100, bigColor) + 12;
    int textW = w - 10 - textX;
    String line1, line2;
    if (detail2.length()) {
      line1 = fitText(sprSmall, detail, 2, textW);
      line2 = fitText(sprSmall, detail2, 2, textW);
    } else {
      wrapTwoLines(sprSmall, detail, 2, textW, line1, line2);
    }
    sprSmall.setTextColor(COL_TEXT, COL_PANEL);
    sprSmall.drawString(line1, textX, progress >= 0 ? 25 : 28, 2);
    sprSmall.setTextColor(detail2.length() ? COL_ACCENT : COL_TEXT, COL_PANEL);
    sprSmall.drawString(line2, textX, progress >= 0 ? 41 : 44, 2);
    if (progress >= 0) drawUsageBar(sprSmall, 10, 60, w - 20, 5, progress, COL_ACCENT);
  }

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
  String corner = s.ok ? uptimeShort(s.uptimeSec) : String("old");
  String key = String("pvenode|") + s.node + "|" + String(cpuPct, 0) + "|" + String(memPct, 0) + "|" + corner;
  if (unchanged(key, cache, force)) return;

  makeSpriteCard(sprSmall, w, h, true);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  sprSmall.drawString(fitText(sprSmall, s.node, 1, w - 60), 10, 5, 1);
  sprSmall.setTextDatum(TR_DATUM);
  sprSmall.setTextColor(s.ok ? COL_DIM : COL_RED, COL_PANEL);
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
