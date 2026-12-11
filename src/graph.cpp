// History graphs: tapping a widget that has one switches it between its normal
// look and a small graph. Weather graphs show the last 24 hours and the next 12
// (the forecast part dimmed), Kp the last 48 hours, and the server, the PC,
// download speed and custom widgets the last hour (collected by Ghostlight, so they fill in after a
// restart).
#include "app.h"

// =========================================================
// WHICH CELLS SHOW A GRAPH
// =========================================================
bool widgetHasGraph(HomeWidgetType type) {
  switch (type) {
    case HOME_WIDGET_OUTDOOR:
    case HOME_WIDGET_RAIN:
    case HOME_WIDGET_WIND:
    case HOME_WIDGET_UV:
    case HOME_WIDGET_KP:
    case HOME_WIDGET_PVE_NODE:
    case HOME_WIDGET_PC:
    case HOME_WIDGET_PIHOLE:
    case HOME_WIDGET_DOWNLOADS:
    case HOME_WIDGET_CUSTOM_1:
    case HOME_WIDGET_CUSTOM_2:
    case HOME_WIDGET_CUSTOM_3:
    case HOME_WIDGET_CUSTOM_4:
      return true;
    default:
      return false;
  }
}

// One bit per cell (screen * CELLS_PER_SCREEN + cell), saved in flash.
bool isGraphCell(int screen, int cell) {
  return (graphCells >> (screen * CELLS_PER_SCREEN + cell)) & 1u;
}

void toggleGraphCell(int screen, int cell) {
  graphCells ^= 1u << (screen * CELLS_PER_SCREEN + cell);
  prefs.putUInt("graphs", graphCells);
}

// =========================================================
// PLOTTING
// =========================================================
uint32_t hashBytes(const void* data, size_t size, uint32_t seed) {
  const uint8_t* p = static_cast<const uint8_t*>(data);
  uint32_t h = seed;
  for (size_t i = 0; i < size; i++) {
    h ^= p[i];
    h *= 16777619u;
  }
  return h;
}

int plotValueY(float value, float lo, float hi, int y, int h) {
  float t = hi > lo ? (value - lo) / (hi - lo) : 0.5f;
  t = constrain(t, 0.0f, 1.0f);
  return y + h - 1 - (int)lroundf(t * (h - 1));
}

namespace {

int plotIndexX(int i, int count, int x, int w) {
  return count > 1 ? x + (int)lroundf((float)i * (w - 1) / (count - 1)) : x + w / 2;
}

}  // namespace

void plotLine(TFT_eSprite& spr, int x, int y, int w, int h, const float* values, int count, float lo, float hi,
              uint16_t color, int dimFrom, uint16_t dimColor) {
  int px = -1, py = -1;
  for (int i = 0; i < count; i++) {
    if (isnan(values[i])) {
      px = -1;
      continue;
    }
    int cx = plotIndexX(i, count, x, w);
    int cy = plotValueY(values[i], lo, hi, y, h);
    uint16_t c = (dimFrom >= 0 && i > dimFrom) ? dimColor : color;
    if (px >= 0) {
      spr.drawLine(px, py, cx, cy, c);
      spr.drawLine(px, py - 1, cx, cy - 1, c);  // 2 px thick
    } else {
      spr.fillRect(cx, cy - 1, 2, 2, c);
    }
    px = cx;
    py = cy;
  }
}

void plotBars(TFT_eSprite& spr, int x, int y, int w, int h, const float* values, int count, float lo, float hi,
              uint16_t (*colorOf)(float value), int dimFrom, uint16_t dimColor) {
  if (count <= 0) return;
  float slot = (float)w / count;
  int base = plotValueY(max(lo, 0.0f), lo, hi, y, h);
  for (int i = 0; i < count; i++) {
    if (isnan(values[i])) continue;
    int x0 = x + (int)(i * slot);
    int x1 = x + (int)((i + 1) * slot) - (slot >= 3.0f ? 1 : 0);
    int barW = max(1, x1 - x0);
    int top = plotValueY(values[i], lo, hi, y, h);
    if (values[i] > 0 && top >= base) top = base - 1;  // tiny values still show
    uint16_t c = (dimFrom >= 0 && i > dimFrom) ? dimColor : colorOf(values[i]);
    if (top <= base) spr.fillRect(x0, top, barW, base - top + 1, c);
    else spr.fillRect(x0, base, barW, top - base + 1, c);  // below zero
  }
}

// =========================================================
// GRAPH WIDGETS
// =========================================================
namespace {

constexpr int PLOT_TOP = 24;
constexpr int PLOT_BOTTOM_MARGIN = 8;
constexpr int SCALE_W = 22;  // room for the max/min labels on the right

uint16_t accentColor(float) { return COL_ACCENT; }

uint16_t kpColor(float kp) {
  if (kp >= 5.0f) return COL_RED;
  if (kp >= 4.0f) return COL_YELLOW;
  return COL_ACCENT;
}

String scaleText(float v) {
  if (fabsf(v) >= 1000000.0f) return String(v / 1000000.0f, fabsf(v) < 10000000.0f ? 1 : 0) + "M";
  if (fabsf(v) >= 1000.0f) return String(v / 1000.0f, fabsf(v) < 10000.0f ? 1 : 0) + "k";
  if (fabsf(v) < 10.0f && fabsf(v - roundf(v)) > 0.05f) return String(v, 1);
  return String((int)lroundf(v));
}

// The card, with a label top left and the current value top right.
void beginCard(int w, int h, const String& label, const String& value, uint16_t valueColor, bool shorten = false) {
  makeSpriteCard(sprSmall, w, h);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  int valueW = measureText(sprSmall, value, TEXT_BODY);
  // A label that doesn't fit is left out (the value's unit says what it is), but a
  // name someone chose is cut short, if there is room for a useful part of it.
  int room = w - 20 - valueW - 6;
  if (measureText(sprSmall, label, TEXT_CAPTION) <= room) drawText(sprSmall, label, 10, CARD_TITLE_Y, TEXT_CAPTION);
  else if (shorten && room >= 24) drawText(sprSmall, fitText(sprSmall, label, TEXT_CAPTION, room), 10, CARD_TITLE_Y, TEXT_CAPTION);
  sprSmall.setTextDatum(TR_DATUM);
  sprSmall.setTextColor(valueColor, COL_PANEL);
  drawText(sprSmall, value, w - 10, 3, TEXT_BODY);
  sprSmall.setTextDatum(TL_DATUM);
}

// Max and min labels to the right of the plot.
void drawScale(int w, int plotY, int plotH, float lo, float hi) {
  sprSmall.setTextDatum(TR_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  drawText(sprSmall, scaleText(hi), w - 10, plotY, TEXT_CAPTION);
  drawText(sprSmall, scaleText(lo), w - 10, plotY + plotH - 8, TEXT_CAPTION);
  sprSmall.setTextDatum(TL_DATUM);
}

void drawNowMarker(int x, int y, int w, int h, int index, int count) {
  if (index < 0 || count < 2) return;
  int nx = plotIndexX(index, count, x, w);
  for (int py = y; py < y + h; py += 3) sprSmall.drawPixel(nx, py, COL_DIM);
}

void drawEmptyGraph(int x, int y, int w, int h, const String& label, const char* message) {
  makeSpriteCard(sprSmall, w, h);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  drawText(sprSmall, label, 10, CARD_TITLE_Y, TEXT_CAPTION);
  drawText(sprSmall, message, 10, 32, TEXT_BODY);
  pushSpriteAndDelete(sprSmall, x, y);
}

bool unchangedGraph(uint32_t hash, uint32_t& cache, bool force) {
  hash = hashBytes(&COL_PANEL, sizeof(COL_PANEL), hash);
  hash = hashBytes(&COL_ACCENT, sizeof(COL_ACCENT), hash);
  hash = hashBytes(&COL_TEXT, sizeof(COL_TEXT), hash);
  if (!force && hash == cache) return true;
  cache = hash;
  return false;
}

// Weather: 24 hours back and 12 ahead, hourly.
void drawWeatherGraph(HomeWidgetType type, int x, int y, int w, int h, uint32_t& cache, bool force) {
  WeatherHistory hist;
  lockData();
  hist = weatherHistory;
  unlockData();

  bool imperial = unitKey == "imperial";
  float values[WEATHER_HOURS];
  const char* label = "";
  String value;
  bool bars = false;
  float minRange = 1.0f;
  bool fromZero = false;
  for (int i = 0; i < hist.count; i++) {
    float v = NAN;
    switch (type) {
      case HOME_WIDGET_OUTDOOR: v = imperial ? hist.temp[i] * 9.0f / 5.0f + 32.0f : hist.temp[i]; break;
      case HOME_WIDGET_WIND:    v = windInUnit(hist.wind[i]); break;
      case HOME_WIDGET_RAIN:    v = imperial ? hist.rain[i] / 25.4f : hist.rain[i]; break;
      default:                  v = hist.uv[i]; break;
    }
    values[i] = v;
  }
  switch (type) {
    case HOME_WIDGET_OUTDOOR: label = "Outdoor";  value = tempText(); minRange = 4.0f; break;
    case HOME_WIDGET_WIND:    label = "Wind";     value = windText(); minRange = 4.0f; fromZero = true; break;
    case HOME_WIDGET_RAIN:    label = "Rain";     value = rainText(); bars = true; fromZero = true;
                              minRange = imperial ? 0.04f : 1.0f; break;
    default:                  label = "UV"; value = isnan(uvIndex) ? String("--") : String(uvIndex, 1);
                              bars = true; fromZero = true; minRange = 3.0f; break;
  }

  uint32_t hash = hashBytes(values, sizeof(float) * hist.count, textHash(value + label));
  hash = hashBytes(&hist.nowIndex, sizeof(hist.nowIndex), hash);
  if (unchangedGraph(hash, cache, force)) return;
  if (hist.count < 2) {
    drawEmptyGraph(x, y, w, h, label, "No data yet");
    return;
  }

  float lo = INFINITY, hi = -INFINITY;
  for (int i = 0; i < hist.count; i++) {
    if (isnan(values[i])) continue;
    lo = min(lo, values[i]);
    hi = max(hi, values[i]);
  }
  if (isinf(lo)) lo = hi = 0;
  if (fromZero) lo = 0;
  if (hi - lo < minRange) {
    float pad = (minRange - (hi - lo)) / 2;
    hi += pad;
    lo = fromZero ? 0 : lo - pad;
    if (fromZero) hi = lo + minRange;
  }

  beginCard(w, h, label, value, COL_TEXT);
  int px = 10, py = PLOT_TOP, pw = w - 20 - SCALE_W, ph = h - PLOT_TOP - PLOT_BOTTOM_MARGIN;
  if (bars) plotBars(sprSmall, px, py, pw, ph, values, hist.count, lo, hi, accentColor, hist.nowIndex, COL_DIM);
  else plotLine(sprSmall, px, py, pw, ph, values, hist.count, lo, hi, COL_ACCENT, hist.nowIndex, COL_DIM);
  drawNowMarker(px, py, pw, ph, hist.nowIndex, hist.count);
  drawScale(w, py, ph, lo, hi);
  pushSpriteAndDelete(sprSmall, x, y);
}

// Kp: the last 48 hours in 3-hour steps, on the fixed 0-9 scale.
void drawKpGraph(int x, int y, int w, int h, uint32_t& cache, bool force) {
  float values[KP_HISTORY];
  int count;
  lockData();
  count = kpHistoryCount;
  memcpy(values, kpHistory, sizeof(values));
  unlockData();

  String value = isnan(kpIndex) ? String("--") : String(kpIndex, 1);
  if (unchangedGraph(hashBytes(values, sizeof(float) * count, textHash(value)), cache, force)) return;
  if (count < 2) {
    drawEmptyGraph(x, y, w, h, "KP 48h", "No data yet");
    return;
  }
  beginCard(w, h, "KP 48h", value, kpColor(isnan(kpIndex) ? 0 : kpIndex));
  int px = 10, py = PLOT_TOP, pw = w - 20 - SCALE_W, ph = h - PLOT_TOP - PLOT_BOTTOM_MARGIN;
  int stormY = plotValueY(5.0f, 0, 9, py, ph);  // Kp 5 = geomagnetic storm
  for (int sx = px; sx < px + pw; sx += 3) sprSmall.drawPixel(sx, stormY, COL_DIM);
  plotBars(sprSmall, px, py, pw, ph, values, count, 0, 9, kpColor);
  drawScale(w, py, ph, 0, 9);
  pushSpriteAndDelete(sprSmall, x, y);
}

// Two percentages on a 0-100 scale: the first in the accent colour, the second
// in the text colour, each named in the top row with its latest value.
// The time axis is fixed (capacity points, newest on the right), so a history
// that is still filling up grows in from the right.
void drawTwoSeriesGraph(int x, int y, int w, int h, uint32_t& cache, bool force, const char* nameA, const char* nameB,
                        const uint8_t* a, const uint8_t* b, int count, int capacity, bool dim, const char* emptyLabel,
                        const char* emptyText) {
  float va[PVE_HISTORY > PC_HISTORY ? PVE_HISTORY : PC_HISTORY];
  float vb[PVE_HISTORY > PC_HISTORY ? PVE_HISTORY : PC_HISTORY];
  count = min(count, capacity);
  int lead = capacity - count;
  int lastA = -1, lastB = -1;
  for (int i = 0; i < capacity; i++) {
    int k = i - lead;
    va[i] = k < 0 || a[k] == 255 ? NAN : a[k];
    vb[i] = k < 0 || b[k] == 255 ? NAN : b[k];
  }
  for (int k = 0; k < count; k++) {
    if (a[k] != 255) lastA = a[k];
    if (b[k] != 255) lastB = b[k];
  }
  uint32_t hash = hashBytes(a, count, hashBytes(b, count, textHash(String(nameA) + nameB + dim)));
  if (unchangedGraph(hash, cache, force)) return;
  if (count < 2) {
    drawEmptyGraph(x, y, w, h, emptyLabel, emptyText);
    return;
  }

  uint16_t colorA = dim ? COL_DIM : COL_ACCENT;
  uint16_t colorB = dim ? COL_DIM : COL_TEXT;
  makeSpriteCard(sprSmall, w, h);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(colorA, COL_PANEL);
  // "CPU 14%" and "RAM 56%"; without the % signs when both don't fit.
  String textA = String(nameA) + " " + (lastA >= 0 ? String(lastA) + "%" : String("--"));
  String textB = String(nameB) + " " + (lastB >= 0 ? String(lastB) + "%" : String("--"));
  if (measureText(sprSmall, textA, TEXT_CAPTION) + 8 + measureText(sprSmall, textB, TEXT_CAPTION) > w - 20) {
    textA.replace("%", "");
    textB.replace("%", "");
  }
  drawText(sprSmall, textA, 10, CARD_TITLE_Y, TEXT_CAPTION);
  sprSmall.setTextDatum(TR_DATUM);
  sprSmall.setTextColor(colorB, COL_PANEL);
  drawText(sprSmall, textB, w - 10, CARD_TITLE_Y, TEXT_CAPTION);
  sprSmall.setTextDatum(TL_DATUM);

  int px = 10, py = 20, pw = w - 20, ph = h - 20 - PLOT_BOTTOM_MARGIN;
  for (int pct = 50; pct < 100; pct += 50) {  // faint 50% line
    int gy = plotValueY(pct, 0, 100, py, ph);
    for (int gx = px; gx < px + pw; gx += 3) sprSmall.drawPixel(gx, gy, COL_STROKE);
  }
  plotLine(sprSmall, px, py, pw, ph, vb, capacity, 0, 100, colorB);
  plotLine(sprSmall, px, py, pw, ph, va, capacity, 0, 100, colorA);
  pushSpriteAndDelete(sprSmall, x, y);
}

// Ad blocker: the share of queries blocked, hour by hour, over the last 24 hours.
void drawPiholeGraph(int x, int y, int w, int h, uint32_t& cache, bool force) {
  PiholeStatus s = piholeSnapshot();
  const char* name = blockerServiceName(integrations.blockerKind);
  String value = s.hasData ? (s.blocking ? String(s.percent, 1) + "%" : String("Off")) : String("--");
  if (s.blocking && measureText(tft, value, TEXT_BODY) + measureText(tft, name, TEXT_CAPTION) > w - 26) {
    value = String(s.percent, 0) + "%";
  }
  uint32_t hash = hashBytes(s.historyTotal, sizeof(uint16_t) * s.historyCount, textHash(value));
  hash = hashBytes(s.historyBlocked, sizeof(uint16_t) * s.historyCount, hash);
  if (unchangedGraph(hash, cache, force)) return;
  if (s.historyCount < 2) {
    drawEmptyGraph(x, y, w, h, name, !s.configured ? "Not set up" : "Loading...");
    return;
  }
  float percent[PIHOLE_HISTORY];
  float hi = 5;  // the scale goes to at least 5%
  for (int i = 0; i < s.historyCount; i++) {
    percent[i] = s.historyTotal[i] ? 100.0f * s.historyBlocked[i] / s.historyTotal[i] : NAN;
    if (!isnan(percent[i])) hi = max(hi, percent[i]);
  }
  hi = ceilf(hi / 5.0f) * 5.0f;
  beginCard(w, h, name, value, s.blocking ? COL_TEXT : COL_RED);
  int px = 10, py = PLOT_TOP, pw = w - 20 - SCALE_W, ph = h - PLOT_TOP - PLOT_BOTTOM_MARGIN;
  plotBars(sprSmall, px, py, pw, ph, percent, s.historyCount, 0, hi, accentColor);
  sprSmall.setTextDatum(TR_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  drawText(sprSmall, String((int)hi) + "%", w - 10, py, TEXT_CAPTION);
  drawText(sprSmall, "0", w - 10, py + ph - 8, TEXT_CAPTION);
  sprSmall.setTextDatum(TL_DATUM);
  pushSpriteAndDelete(sprSmall, x, y);
}

// Room for the longest history. Drawing only happens on the UI task, so the
// graphs can share it.
float plotScratch[max(DOWNLOADS_HISTORY, CUSTOM_HISTORY)];

// A custom widget's number over the last hour, on a scale that fits it.
void drawCustomGraph(int index, int x, int y, int w, int h, uint32_t& cache, bool force) {
  CustomStatus s = customSnapshot(index);
  int count = customHistorySnapshot(index, plotScratch);
  String value = s.hasData ? String(s.text) + s.unit : String("--");
  if (measureText(tft, value, TEXT_BODY) > w - 20) value = s.text;
  uint32_t hash = textHash(value + s.name + s.ok);
  if (unchangedGraph(hashBytes(plotScratch, sizeof(float) * count, hash), cache, force)) return;

  float lo = INFINITY, hi = -INFINITY;
  int points = 0;
  for (int i = 0; i < count; i++) {
    if (isnan(plotScratch[i])) continue;
    lo = min(lo, plotScratch[i]);
    hi = max(hi, plotScratch[i]);
    points++;
  }
  if (points < 2) {
    drawEmptyGraph(x, y, w, h, s.name, !s.configured ? "Not set up" : s.hasData && !s.numeric ? "Not a number" : "Collecting...");
    return;
  }
  // A little room above and below, and a flat line in the middle.
  float room = max((hi - lo) * 0.08f, max(fabsf(hi) * 0.005f, 0.05f));
  bool positive = lo >= 0;
  lo -= room;
  hi += room;
  if (positive) lo = max(lo, 0.0f);

  // Newest on the right, so a new history grows in from the right.
  int lead = CUSTOM_HISTORY - count;
  memmove(plotScratch + lead, plotScratch, sizeof(float) * count);
  for (int i = 0; i < lead; i++) plotScratch[i] = NAN;

  beginCard(w, h, s.name, value, s.ok ? COL_TEXT : COL_DIM, true);
  int px = 10, py = PLOT_TOP, pw = w - 20 - SCALE_W - 4, ph = h - PLOT_TOP - PLOT_BOTTOM_MARGIN;
  plotLine(sprSmall, px, py, pw, ph, plotScratch, CUSTOM_HISTORY, lo, hi, s.ok ? COL_ACCENT : COL_DIM);
  drawScale(w, py, ph, lo, hi);
  pushSpriteAndDelete(sprSmall, x, y);
}

// Download speed over the last hour, in MB/s. The scale goes up in
// round steps (10, 20, 50, 100...) so it doesn't jump with every point.
void drawDownloadsGraph(int x, int y, int w, int h, uint32_t& cache, bool force) {
  static uint16_t raw[DOWNLOADS_HISTORY];  // drawing only happens on the UI task
  int count = downloadsHistorySnapshot(raw);
  DownloadsStatus s = downloadsSnapshot();
  String value;
  uint16_t valueColor = COL_TEXT;
  if (!s.hasData || !s.ok) {
    value = "--";
    valueColor = COL_DIM;
  } else if (s.paused) {
    value = "Paused";
    valueColor = COL_YELLOW;
  } else {
    double mb = s.downBps / (1024.0 * 1024.0);
    value = String(mb, mb < 10 ? 1 : 0);
  }
  if (unchangedGraph(hashBytes(raw, sizeof(uint16_t) * count, textHash(value + valueColor)), cache, force)) return;
  if (count < 2) {
    drawEmptyGraph(x, y, w, h, "DL MB/s", !s.configured ? "Not set up" : "Collecting...");
    return;
  }

  // Fixed time axis, newest on the right, so a new history grows in from the right.
  float* values = plotScratch;
  int lead = DOWNLOADS_HISTORY - count;
  float top = 0;
  for (int i = 0; i < DOWNLOADS_HISTORY; i++) {
    int k = i - lead;
    values[i] = k < 0 || raw[k] == DOWNLOADS_NO_DATA ? NAN : raw[k] / 10.0f;
    if (!isnan(values[i])) top = max(top, values[i]);
  }
  float hi = 1;
  const float steps[3] = {1, 2, 5};
  for (float decade = 1; hi < top; decade *= 10) {
    for (float step : steps) {
      hi = step * decade;
      if (hi >= top) break;
    }
  }

  beginCard(w, h, "DL MB/s", value, valueColor);
  int px = 10, py = PLOT_TOP, pw = w - 20 - SCALE_W, ph = h - PLOT_TOP - PLOT_BOTTOM_MARGIN;
  plotLine(sprSmall, px, py, pw, ph, values, DOWNLOADS_HISTORY, 0, hi, COL_ACCENT);
  drawScale(w, py, ph, 0, hi);
  pushSpriteAndDelete(sprSmall, x, y);
}

}  // namespace

void drawGraphWidget(HomeWidgetType type, int x, int y, int w, int h, uint32_t& cache, bool force) {
  switch (type) {
    case HOME_WIDGET_OUTDOOR:
    case HOME_WIDGET_RAIN:
    case HOME_WIDGET_WIND:
    case HOME_WIDGET_UV:
      drawWeatherGraph(type, x, y, w, h, cache, force);
      break;
    case HOME_WIDGET_KP:
      drawKpGraph(x, y, w, h, cache, force);
      break;
    case HOME_WIDGET_PVE_NODE: {
      PveHistory hist;
      pveHistorySnapshot(hist);
      PveStatus s = pveSnapshot();
      const char* empty = !s.configured ? "Not set up" : "Collecting...";
      drawTwoSeriesGraph(x, y, w, h, cache, force, "CPU", "RAM", hist.cpu, hist.mem, hist.count, PVE_HISTORY, !s.ok,
                         (String(serverServiceName(integrations.serverKind)) + " 1h").c_str(), empty);
      break;
    }
    case HOME_WIDGET_PC:
      drawTwoSeriesGraph(x, y, w, h, cache, force, "CPU", "GPU", pcCpuHistory, pcGpuHistory, pcHistoryCount,
                         PC_HISTORY, !pcStatsFresh(), "PC 1h", pcStats.hasData ? "Collecting..." : "No data yet");
      break;
    case HOME_WIDGET_PIHOLE:
      drawPiholeGraph(x, y, w, h, cache, force);
      break;
    case HOME_WIDGET_DOWNLOADS:
      drawDownloadsGraph(x, y, w, h, cache, force);
      break;
    case HOME_WIDGET_CUSTOM_1:
    case HOME_WIDGET_CUSTOM_2:
    case HOME_WIDGET_CUSTOM_3:
    case HOME_WIDGET_CUSTOM_4:
      drawCustomGraph(type - HOME_WIDGET_CUSTOM_1, x, y, w, h, cache, force);
      break;
    default:
      break;
  }
}
