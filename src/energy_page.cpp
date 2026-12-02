// The Energy page: the Octopus Agile price now and next, the cheapest two hours
// coming up, and a bar chart of every price published from now on.
#include "app.h"

namespace {

constexpr int NOW_Y = 42;
constexpr int NOW_H = 70;
constexpr int CHART_Y = 120;
constexpr int CHART_H = 110;
constexpr int CARBON_Y = 238;
constexpr int CARBON_H = 30;
constexpr int CARD_X = 8;
constexpr int CARD_W = 224;
constexpr int CHART_PART_H = CHART_H / 2;  // drawn in two halves to keep sprites small
constexpr int CHEAP_SLOTS = 4;             // two hours

AgileStatus data;  // copies for drawing (too big for the stack)
CarbonStatus carbonData;
uint32_t cacheNow = 0;
uint32_t cacheChart = 0;
uint32_t cacheCarbon = 0;

String timeOfDay(time_t t) {
  struct tm tmLocal;
  localtime_r(&t, &tmLocal);
  return formatMinuteOfDay(tmLocal.tm_hour * 60 + tmLocal.tm_min);
}

// "15:00" / "3pm" for the chart's time axis ("15" when space is short).
String hourLabel(time_t t, bool roomy) {
  struct tm tmLocal;
  localtime_r(&t, &tmLocal);
  if (use12HourClock()) {
    int h = tmLocal.tm_hour % 12;
    return String(h == 0 ? 12 : h) + (tmLocal.tm_hour < 12 ? "am" : "pm");
  }
  char buf[8];
  snprintf(buf, sizeof(buf), roomy ? "%02d:00" : "%02d", tmLocal.tm_hour);
  return String(buf);
}

// The cheapest run of CHEAP_SLOTS back-to-back slots from `from` on. Returns its
// first index (or -1) and the average price.
int cheapestWindow(const AgileStatus& s, int from, float& average) {
  int best = -1;
  float bestSum = 0;
  for (int i = max(from, 0); i + CHEAP_SLOTS <= s.count; i++) {
    float sum = 0;
    bool contiguous = true;
    for (int k = 0; k < CHEAP_SLOTS; k++) {
      sum += s.slots[i + k].price;
      if (k > 0 && s.slots[i + k].start != s.slots[i + k - 1].start + 1800) contiguous = false;
    }
    if (contiguous && (best < 0 || sum < bestSum)) {
      best = i;
      bestSum = sum;
    }
  }
  average = best >= 0 ? bestSum / CHEAP_SLOTS : 0;
  return best;
}

void drawMessageCard(TFT_eSprite& spr, int w, int h, const char* label, const String& big, const String& detail) {
  spr.setTextDatum(TL_DATUM);
  spr.setTextColor(COL_DIM, COL_PANEL);
  drawText(spr, label, 10, CARD_TITLE_Y, TEXT_CAPTION);
  drawBigValue(spr, big, 10, 28, w - 20, COL_TEXT);
  spr.setTextColor(COL_ACCENT, COL_PANEL);
  drawText(spr, fitText(spr, detail, TEXT_CAPTION, w - 20), 10, h - 16, TEXT_CAPTION);
}

// Top card: the price now (big), until when, and the next price.
void drawNowCard(bool capture) {
  makeSpriteCard(sprSmall, CARD_W, NOW_H);
  const int w = CARD_W;
  time_t now = time(nullptr);
  int idx = agileSlotAt(data, now);

  if (!data.configured) {
    drawMessageCard(sprSmall, w, NOW_H, "Energy", "Not set up", "Choose your region on the web page");
  } else if (!data.hasData || idx < 0) {
    drawMessageCard(sprSmall, w, NOW_H, "Agile price", data.problem[0] ? String(data.problem) : String("Loading..."),
                    data.hasData ? "No price for now yet" : "Getting prices from Octopus");
  } else {
    const AgileSlot& cur = data.slots[idx];
    sprSmall.setTextDatum(TL_DATUM);
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    drawText(sprSmall, "Now, until " + timeOfDay(cur.start + 1800), 10, CARD_TITLE_Y, TEXT_CAPTION);
    sprSmall.setTextColor(agilePriceColor(cur.price), COL_PANEL);
    String big = agilePriceText(cur.price);
    if (measureText(sprSmall, big, TEXT_DISPLAY) <= 140) drawText(sprSmall, big, 8, 18, TEXT_DISPLAY);
    else drawText(sprSmall, big, 10, 28, TEXT_VALUE);

    sprSmall.setTextDatum(TR_DATUM);
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    drawText(sprSmall, "Next", w - 10, CARD_TITLE_Y, TEXT_CAPTION);
    if (idx + 1 < data.count && data.slots[idx + 1].start == cur.start + 1800) {
      float next = data.slots[idx + 1].price;
      sprSmall.setTextColor(agilePriceColor(next), COL_PANEL);
      drawText(sprSmall, agilePriceText(next), w - 10, 20, TEXT_VALUE);
      float diff = next - cur.price;
      sprSmall.setTextColor(COL_DIM, COL_PANEL);
      drawText(sprSmall, String(diff >= 0 ? "+" : "") + String(diff, 1) + "p", w - 10, 47, TEXT_CAPTION);  // on the price's baseline
    } else {
      sprSmall.setTextColor(COL_DIM, COL_PANEL);
      drawText(sprSmall, "--", w - 10, 20, TEXT_VALUE);
    }
    sprSmall.setTextDatum(TL_DATUM);
  }
  (void)capture;
  pushSpriteAndDelete(sprSmall, CARD_X, NOW_Y);
}

// The chart card, drawn with its top at -offsetY into a sprite of half its
// height (the sprite clips the rest).
void drawChartInto(TFT_eSprite& spr, int offsetY) {
  const int w = CARD_W;
  spr.fillSprite(COL_BG);
  spr.fillRoundRect(0, -offsetY, w, CHART_H, 10, COL_PANEL);
  spr.drawRoundRect(0, -offsetY, w, CHART_H, CARD_RADIUS, COL_STROKE);
  auto Y = [offsetY](int y) { return y - offsetY; };

  time_t now = time(nullptr);
  int idx = agileSlotAt(data, now);
  if (!data.configured || !data.hasData || idx < 0) {
    spr.setTextDatum(TL_DATUM);
    spr.setTextColor(COL_DIM, COL_PANEL);
    drawText(spr, "Prices", 10, Y(CARD_TITLE_Y), TEXT_CAPTION);
    drawText(spr, data.configured ? "Waiting for prices" : "Octopus Agile is off", 10, Y(40), TEXT_BODY);
    return;
  }

  // Header: the cheapest two hours coming up.
  float average;
  int cheap = cheapestWindow(data, idx, average);
  spr.setTextDatum(TL_DATUM);
  spr.setTextColor(COL_DIM, COL_PANEL);
  drawText(spr, "Cheapest 2 hours", 10, Y(CARD_TITLE_Y), TEXT_CAPTION);
  spr.setTextDatum(TR_DATUM);
  drawText(spr, "Average", w - 10, Y(CARD_TITLE_Y), TEXT_CAPTION);
  if (cheap >= 0) {
    String window = timeOfDay(data.slots[cheap].start) + " - " + timeOfDay(data.slots[cheap].start + CHEAP_SLOTS * 1800);
    spr.setTextDatum(TL_DATUM);
    spr.setTextColor(COL_TEXT, COL_PANEL);
    drawText(spr, window, 10, Y(19), TEXT_BODY);
    spr.setTextDatum(TR_DATUM);
    spr.setTextColor(agilePriceColor(average), COL_PANEL);
    drawText(spr, agilePriceText(average), w - 10, Y(19), TEXT_BODY);
  } else {
    spr.setTextDatum(TL_DATUM);
    spr.setTextColor(COL_DIM, COL_PANEL);
    drawText(spr, "Not enough prices yet", 10, Y(19), TEXT_BODY);
  }

  // Bars from now to the last published price.
  const int n = data.count - idx;
  const int plotX = 34, plotW = w - 10 - plotX;
  const int plotY = 38, plotH = 50;
  float lo = 0, hi = 10;
  for (int i = idx; i < data.count; i++) {
    lo = min(lo, data.slots[i].price);
    hi = max(hi, data.slots[i].price);
  }
  hi = ceilf(hi / 5.0f) * 5.0f;
  if (lo < 0) lo = floorf(lo / 5.0f) * 5.0f;

  spr.setTextDatum(TR_DATUM);
  spr.setTextColor(COL_DIM, COL_PANEL);
  drawText(spr, String((int)hi) + "p", plotX - 4, Y(plotY), TEXT_CAPTION);
  drawText(spr, String((int)lo) + "p", plotX - 4, Y(plotY + plotH - 8), TEXT_CAPTION);
  if (lo < 0) {
    int zeroY = plotValueY(0, lo, hi, Y(plotY), plotH);
    spr.drawFastHLine(plotX, zeroY, plotW, COL_STROKE);
  }

  float slotW = (float)plotW / n;
  int base = plotValueY(0, lo, hi, Y(plotY), plotH);
  for (int i = 0; i < n; i++) {
    float p = data.slots[idx + i].price;
    int x0 = plotX + (int)(i * slotW);
    int x1 = plotX + (int)((i + 1) * slotW) - (slotW >= 3.0f ? 1 : 0);
    int barW = max(1, x1 - x0);
    int top = plotValueY(p, lo, hi, Y(plotY), plotH);
    uint16_t c = agilePriceColor(p);
    if (top < base) spr.fillRect(x0, top, barW, base - top, c);
    else spr.fillRect(x0, base, barW, max(1, top - base), c);
  }
  // The cheapest window, underlined.
  if (cheap >= 0) {
    int x0 = plotX + (int)((cheap - idx) * slotW);
    int x1 = plotX + (int)((cheap - idx + CHEAP_SLOTS) * slotW);
    spr.fillRect(x0, Y(plotY + plotH + 2), max(2, x1 - x0 - 1), 2, COL_GREEN);
  }

  // Time axis: a label every 3 or 6 hours, on the hour.
  int stepHours = n <= 36 ? 3 : 6;
  bool roomy = slotW * stepHours * 2 >= 34;
  spr.setTextDatum(TC_DATUM);
  spr.setTextColor(COL_DIM, COL_PANEL);
  for (int i = 0; i < n; i++) {
    time_t t = data.slots[idx + i].start;
    struct tm tmLocal;
    localtime_r(&t, &tmLocal);
    if (tmLocal.tm_min != 0 || tmLocal.tm_hour % stepHours != 0) continue;
    int lx = plotX + (int)(i * slotW);
    String label = hourLabel(t, roomy);
    int half = measureText(spr, label, TEXT_CAPTION) / 2;
    if (lx - half < 4 || lx + half > w - 4) continue;
    spr.drawFastVLine(lx, Y(plotY + plotH + 5), 2, COL_DIM);
    drawText(spr, label, lx, Y(plotY + plotH + 8), TEXT_CAPTION);
  }
  spr.setTextDatum(TL_DATUM);
}

// Bottom strip: the grid's carbon intensity now, and the greenest two hours
// coming up.
void drawCarbonCard() {
  makeSpriteCard(sprSmall, CARD_W, CARBON_H);
  const int w = CARD_W;
  time_t now = time(nullptr);
  int idx = carbonSlotAt(carbonData, now);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  drawText(sprSmall, "Grid", 10, 13, TEXT_CAPTION);
  if (idx < 0) {
    drawText(sprSmall, carbonData.problem[0] ? carbonData.problem : "Loading carbon forecast", 40, 13, TEXT_CAPTION);
  } else {
    const CarbonSlot& cur = carbonData.slots[idx];
    uint16_t color = carbonIndexColor(cur.index);
    String value = String(cur.forecast) + "g";
    sprSmall.setTextColor(color, COL_PANEL);
    drawText(sprSmall, value, 38, 7, TEXT_BODY);
    int x = 38 + measureText(sprSmall, value, TEXT_BODY) + 6;
    drawText(sprSmall, carbonIndexName(cur.index), x, 13, TEXT_CAPTION);
    const int leftEnd = x + measureText(sprSmall, carbonIndexName(cur.index), TEXT_CAPTION) + 8;

    // The greenest run of four half hours (two hours) from now on.
    int best = -1;
    long bestSum = 0;
    for (int i = idx; i + 4 <= carbonData.count; i++) {
      long sum = 0;
      for (int k = 0; k < 4; k++) sum += carbonData.slots[i + k].forecast;
      if (best < 0 || sum < bestSum) {
        best = i;
        bestSum = sum;
      }
    }
    if (best >= 0) {
      sprSmall.setTextDatum(TR_DATUM);
      sprSmall.setTextColor(COL_DIM, COL_PANEL);
      // "Greenest 4:00 AM", or just the time when a long index name ("Moderate") leaves no room.
      String when = timeOfDay(carbonData.slots[best].start);
      String text = "Greenest " + when;
      if (w - 10 - measureText(sprSmall, text, TEXT_CAPTION) < leftEnd) text = when;
      drawText(sprSmall, text, w - 10, 13, TEXT_CAPTION);
      sprSmall.setTextDatum(TL_DATUM);
    }
  }
  pushSpriteAndDelete(sprSmall, CARD_X, CARBON_Y);
}

void drawChartPart(int part) {
  beginSprite(sprSmall, CARD_W, CHART_PART_H);
  drawChartInto(sprSmall, part * CHART_PART_H);
  pushSpriteAndDelete(sprSmall, CARD_X, CHART_Y + part * CHART_PART_H);
}

uint32_t dataHash(int idx) {
  uint32_t h = hashBytes(&data.count, sizeof(data.count));
  h = hashBytes(data.slots, sizeof(AgileSlot) * data.count, h);
  h = hashBytes(&idx, sizeof(idx), h);
  h = hashBytes(&data.configured, sizeof(data.configured), h);
  h = hashBytes(&data.hasData, sizeof(data.hasData), h);
  h = hashBytes(data.problem, strlen(data.problem), h);
  uint16_t colors[3] = {COL_PANEL, COL_ACCENT, COL_TEXT};
  return hashBytes(colors, sizeof(colors), h);
}

}  // namespace

void drawEnergyPageFull() {
  drawBackground();
  drawTopBar("Energy");
  drawNavBar();
  pageDirty = false;
  lastDrawnPage = PAGE_ENERGY;
  cacheNow = 0;
  cacheChart = 0;
  cacheCarbon = 0;
  updateEnergyDynamic();
}

void updateEnergyDynamic() {
  agileSnapshot(data);
  int idx = agileSlotAt(data, time(nullptr));
  uint32_t h = dataHash(idx);
  // The chart's axis labels follow the clock format; the "now" card also the minute.
  uint32_t nowKey = hashBytes(&h, sizeof(h), textHash(clockFormatKey));
  spriteAllocFailed = false;
  if (nowKey != cacheNow) {
    cacheNow = nowKey;
    drawNowCard(false);
    if (spriteAllocFailed) cacheNow = 0;  // try again next second
  }
  spriteAllocFailed = false;
  if (nowKey != cacheChart) {
    cacheChart = nowKey;
    drawChartPart(0);
    drawChartPart(1);
    if (spriteAllocFailed) cacheChart = 0;
  }
  spriteAllocFailed = false;

  carbonSnapshot(carbonData);
  int cidx = carbonSlotAt(carbonData, time(nullptr));
  uint32_t carbonKey = hashBytes(carbonData.slots, sizeof(CarbonSlot) * carbonData.count,
                                 hashBytes(&cidx, sizeof(cidx), textHash(String(carbonData.problem) + clockFormatKey)));
  if (carbonKey != cacheCarbon) {
    cacheCarbon = carbonKey;
    drawCarbonCard();
    if (spriteAllocFailed) cacheCarbon = 0;
  }
  spriteAllocFailed = false;
}

// Sample prices for previews (demo=1): a typical winter day from now on.
void fillDemoPrices() {
  data = AgileStatus{};
  data.configured = data.ok = data.hasData = true;
  time_t start = time(nullptr) / 1800 * 1800;
  for (int i = 0; i < 70; i++) {
    time_t t = start + (time_t)i * 1800;
    struct tm tmLocal;
    localtime_r(&t, &tmLocal);
    float hour = tmLocal.tm_hour + tmLocal.tm_min / 60.0f;
    float p = 22.0f + 4.0f * sinf((hour - 9.0f) / 24.0f * 2 * PI);  // daytime bump
    if (hour >= 16 && hour < 19) p += 14.0f;                        // evening peak
    if (hour >= 1 && hour < 5) p -= 11.0f;                          // overnight dip
    if (i == 40) p = -1.5f;                                        // a negative slot
    data.slots[data.count++] = {t, p};
  }
}

// /api/widget?type=energy&part=0|1|2|3: the now card, one half of the chart,
// or the carbon strip.
void drawEnergyPreview(int part, bool demo) {
  if (demo) {
    fillDemoPrices();
    carbonData = CarbonStatus{};
    carbonData.ok = carbonData.hasData = true;
    time_t start = time(nullptr) / 1800 * 1800;
    for (int i = 0; i < 48; i++) {
      uint16_t g = 120 + (uint16_t)(80 * sinf(i / 48.0f * 2 * PI));
      carbonData.slots[carbonData.count++] = {start + (time_t)i * 1800, g, (uint8_t)(g < 100 ? 1 : g < 160 ? 2 : 3)};
    }
  } else {
    agileSnapshot(data);
    carbonSnapshot(carbonData);
  }
  if (part == 0) drawNowCard(true);
  else if (part == 3) drawCarbonCard();
  else drawChartPart(part == 1 ? 0 : 1);
}
