// Drawing primitives shared by all screens.
#include "app.h"

// Where pages are drawn: the screen, or a strip of a screenshot (see
// handleScreenshot), which is why page code draws through gfx, not tft.
TFT_eSPI* gfx = &tft;
TFT_eSprite* captureStrip = nullptr;

// =========================================================
// DRAW HELPERS
// =========================================================
// Cards are a panel with a quiet outline; accent = true outlines one in the
// accent colour to make it stand out.
void drawCard(int x, int y, int w, int h, bool accent) {
  gfx->fillRoundRect(x, y, w, h, CARD_RADIUS, COL_PANEL);
  gfx->drawRoundRect(x, y, w, h, CARD_RADIUS, accent ? COL_ACCENT : COL_STROKE);
}

// =========================================================
// TEXT
// =========================================================
namespace {

const uint8_t* fontFor(uint8_t size) {
  switch (size) {
    case TEXT_CAPTION: return FONT_CAPTION;
    case TEXT_VALUE:   return FONT_VALUE;
    case TEXT_DISPLAY: return FONT_DISPLAY;
    default:           return FONT_BODY;
  }
}

// Loads the font for a size into g unless it already has it.
void useFont(TFT_eSPI& g, uint8_t size) {
  const uint8_t* font = fontFor(size);
  if (g.fontLoaded && g.gFont.gArray == font) return;
  g.loadFont(font);
  g.setTextWrap(false, false);  // smooth text wraps by default; callers shorten it instead
}

// How far down to move text so its baseline lands where the built-in font
// of the same number would have put it, for the current datum.
int baselineShift(TFT_eSPI& g, uint8_t size) {
  int oldH, oldBase;  // height and baseline of TFT_eSPI fonts 1, 2, 4 and 6
  switch (size) {
    case TEXT_CAPTION: oldH = 8;  oldBase = 7;  break;
    case TEXT_VALUE:   oldH = 26; oldBase = 19; break;
    case TEXT_DISPLAY: oldH = 48; oldBase = 36; break;
    default:           oldH = 16; oldBase = 13; break;
  }
  int asc = g.gFont.maxAscent, h = g.gFont.yAdvance;
  switch (g.getTextDatum()) {
    case TL_DATUM: case TC_DATUM: case TR_DATUM: return oldBase - asc;
    case ML_DATUM: case MC_DATUM: case MR_DATUM: return (oldBase - oldH / 2) - (asc - h / 2);
    case BL_DATUM: case BC_DATUM: case BR_DATUM: return (oldBase - oldH) - (asc - h);
    default: return 0;  // baseline datums
  }
}

// A sprite that couldn't be made (memory was short) must not be drawn in: for
// smooth fonts TFT_eSprite then makes a glyph-sized sprite of its own.
bool canDraw(TFT_eSPI& g) {
  return &g == &tft || static_cast<TFT_eSprite&>(g).created();
}

}  // namespace

void drawText(TFT_eSPI& g, const String& text, int x, int y, uint8_t size) {
  if (!text.length() || !canDraw(g)) return;
  useFont(g, size);
  g.drawString(text, x, y + baselineShift(g, size));
}

void drawTextCentre(TFT_eSPI& g, const String& text, int x, int y, uint8_t size) {
  uint8_t datum = g.getTextDatum();
  g.setTextDatum(TC_DATUM);
  drawText(g, text, x, y, size);
  g.setTextDatum(datum);
}

int measureText(TFT_eSPI& g, const String& text, uint8_t size) {
  useFont(g, size);
  return g.textWidth(text);
}

int textH(TFT_eSPI& g, uint8_t size) {
  useFont(g, size);
  return g.fontHeight();
}

// =========================================================
// LOGO
// =========================================================
// A small screen with two corners cut off and a pixel smile. The web pages have
// the same one as an SVG (LOGO_SHAPES in web_style.cpp).
bool logoSmileIsCyan() {
  return COL_ACCENT == 0xF81F || COL_ACCENT == 0xF97F;
}

void drawLogo(int x, int y) {
  const int cut = 6;      // how much the top right and bottom left corners lose
  const int border = 2;
  // One row at a time, the outline first and then the inside over it.
  for (int inset = 0; inset <= border; inset += border) {
    const int size = LOGO_SIZE - 2 * inset;
    const int c = cut - inset / 2;  // keeps the diagonal edges as thick as the straight ones
    const uint16_t color = inset ? COL_PANEL : COL_ACCENT;
    for (int row = 0; row < size; row++) {
      int left = max(0, c - (size - 1 - row));
      int right = max(0, c - row);
      gfx->drawFastHLine(x + inset + left, y + inset + row, size - left - right, color);
    }
  }
  gfx->fillRect(x + 10, y + 11, 4, 7, COL_ACCENT);  // eyes
  gfx->fillRect(x + 20, y + 11, 4, 7, COL_ACCENT);
  const uint16_t smile = logoSmileIsCyan() ? 0x07FF : 0xF95A;
  gfx->fillRect(x + 10, y + 21, 2, 3, smile);
  gfx->fillRect(x + 22, y + 21, 2, 3, smile);
  gfx->fillRect(x + 10, y + 24, 14, 2, smile);
}

// =========================================================
// BACKGROUND AND BURN-IN PROTECTION
// =========================================================
// The screen behind the cards: COL_BG, with the chosen pattern between the top
// bar and the nav bar. Cards are pushed with see-through corners, so the
// pattern shows around them.
void drawBackground() {
  gfx->fillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  const int top = TOPBAR_H, bottom = SCREEN_H - NAV_H;
  if (bgPattern == BG_GRID) {
    uint16_t dot = tint(COL_STROKE, COL_BG, 140);
    uint16_t cross = tint(COL_STROKE, COL_BG, 200);
    for (int y = top + 4; y < bottom; y += 12) {
      for (int x = 4; x < SCREEN_W; x += 12) {
        bool major = ((x - 4) / 12) % 4 == 0 && ((y - top - 4) / 12) % 4 == 0;
        if (major) {  // a small cross every 48 px
          gfx->drawFastHLine(x - 1, y, 3, cross);
          gfx->drawFastVLine(x, y - 1, 3, cross);
        } else {
          gfx->drawPixel(x, y, dot);
        }
      }
    }
  } else if (bgPattern == BG_SCANLINES) {
    uint16_t line = tint(COL_PANEL, COL_BG, 210);
    for (int y = top + 1; y < bottom; y += 3) gfx->drawFastHLine(0, y, SCREEN_W, line);
  }
}

// Every few minutes the whole picture moves to the next of nine positions, up
// to 2 px from the centre, so no pixel shows the same thing all day.
void updatePixelShift() {
  static const int8_t OFFSETS[9][2] = {{0, 0},  {2, 0},   {2, 2},  {0, 2},  {-2, 2},
                                       {-2, 0}, {-2, -2}, {0, -2}, {2, -2}};
  static uint8_t step = 0;
  static unsigned long lastShiftMs = 0;
  uint8_t next = step;
  if (!pixelShiftEnabled) {
    next = 0;
  } else if (millis() - lastShiftMs >= PIXEL_SHIFT_MS && !focusMenuOpen && !alertDialogOpen && !screensaverActive) {
    lastShiftMs = millis();
    next = (step + 1) % 9;
  }
  if (next == step) return;
  step = next;
  // Clear the whole panel first: a full-screen fill at the new offset would
  // miss the strip the old offset drew into.
  tft.setOrigin(0, 0);
  tft.fillScreen(COL_BG);
  tft.setOrigin(OFFSETS[step][0], OFFSETS[step][1]);
  pageDirty = true;
}

uint16_t tint(uint16_t fg, uint16_t bg, uint8_t alpha) {
  return tft.alphaBlend(alpha, fg, bg);
}

// Shortens text with ".." until it fits in maxW pixels.
String fitText(TFT_eSPI& g, const String& text, uint8_t font, int maxW) {
  if (measureText(g, text, font) <= maxW) return text;
  String cut = text;
  while (cut.length() > 1 && measureText(g, cut + "..", font) > maxW) cut.remove(cut.length() - 1);
  return cut + "..";
}

// A card's big value: font 4 when it fits, otherwise the smaller font 2.
// Returns the width it used.
int drawBigValue(TFT_eSprite& spr, const String& text, int x, int y, int maxW, uint16_t color) {
  spr.setTextColor(color, COL_PANEL);
  int w4 = measureText(spr, text, TEXT_VALUE);
  if (w4 <= maxW) {
    drawText(spr, text, x, y, TEXT_VALUE);
    return w4;
  }
  String fitted = fitText(spr, text, TEXT_BODY, maxW);
  drawText(spr, fitted, x, y + 5, TEXT_BODY);
  return measureText(spr, fitted, TEXT_BODY);
}

// A card's bottom line: font 2 when it fits in maxW, otherwise font 1
// (shortened if need be). y is where font 2 goes; uses the current datum.
void drawCardDetail(TFT_eSprite& spr, const String& text, int x, int y, int maxW, uint16_t color, uint8_t size) {
  if (!text.length()) return;
  spr.setTextColor(color, COL_PANEL);
  if (size == TEXT_BODY && measureText(spr, text, TEXT_BODY) <= maxW) drawText(spr, text, x, y, TEXT_BODY);
  else drawText(spr, fitText(spr, text, TEXT_CAPTION, maxW), x, y + 4, TEXT_CAPTION);
}

namespace {
// The compact clock sits right of the title, left of the sleep button.
const int TOPBAR_CLOCK_RIGHT = SCREEN_W - 37;
const int TOPBAR_CLOCK_GAP = 8;  // between the title and the clock
const int TOPBAR_TITLE_X = 8;    // the cards' left edge
const int TOPBAR_BASELINE = 26;  // title and clock
int topBarTitleRight = 0;     // where the title text ends
int topBarClockLeft = 0;      // left edge of the clock last drawn (0 = none)
uint32_t topBarClockHash = 0;
}  // namespace

// The title (large when it fits), room for the compact clock, and the sleep
// button: a round power button, filled with the accent while the screen is dimmed.
void drawTopBar(const String& title) {
  gfx->fillRect(0, 0, SCREEN_W, TOPBAR_H, COL_BG);

  gfx->setTextDatum(TL_DATUM);
  gfx->setTextColor(COL_TEXT, COL_BG);
  // Large (font 4) when it still leaves room for the compact clock.
  int clockW = max(measureText(*gfx, use12HourClock() ? "00:00 AM" : "00:00", TEXT_BODY),
                   measureText(*gfx, use12HourClock() ? "00:00 PM" : "00:00", TEXT_BODY));
  uint8_t font = TOPBAR_TITLE_X + measureText(*gfx, title, TEXT_VALUE) + TOPBAR_CLOCK_GAP + clockW <= TOPBAR_CLOCK_RIGHT
                     ? TEXT_VALUE : TEXT_BODY;
  String shown = fitText(*gfx, title, font, TOPBAR_CLOCK_RIGHT - TOPBAR_TITLE_X);
  // Both sizes sit on the same baseline as the clock (TOPBAR_BASELINE).
  drawText(*gfx, shown, TOPBAR_TITLE_X, font == TEXT_VALUE ? TOPBAR_BASELINE - 19 : TOPBAR_BASELINE - 13, font);
  topBarTitleRight = TOPBAR_TITLE_X + measureText(*gfx, shown, font);
  topBarClockLeft = 0;
  topBarClockHash = 0;

  const int cx = SCREEN_W - 20;
  const int cy = 18;
  bool sleeping = sleepDimmed || sleepOff;
  uint16_t bg = sleeping ? COL_ACCENT : COL_PANEL;
  uint16_t fg = sleeping ? TFT_BLACK : COL_DIM;
  gfx->fillCircle(cx, cy, 12, bg);
  gfx->drawCircle(cx, cy + 1, 6, fg);
  gfx->drawCircle(cx, cy + 1, 5, fg);  // 2 px ring
  gfx->fillRect(cx - 3, cy - 7, 7, 5, bg);  // gap at the top of the ring
  gfx->fillRect(cx - 1, cy - 7, 2, 7, fg);  // the stroke
}

// Shows the time in the title bar (show = true) or clears it. Skipped when the
// clock is unset or wouldn't fit next to a long title. Call every second.
void updateTopBarClock(bool show) {
  time_t now = time(nullptr);
  String text;
  if (show && now > 1600000000) {  // the clock has been set
    struct tm tmNow;
    localtime_r(&now, &tmNow);
    text = formatClockParts(tmNow, false);
    if (TOPBAR_CLOCK_RIGHT - measureText(*gfx, text, TEXT_BODY) < topBarTitleRight + TOPBAR_CLOCK_GAP) text = "";
  }
  uint32_t hash = textHash(text + "|" + String(COL_DIM) + "|" + String(COL_BG));
  if (hash == topBarClockHash) return;
  topBarClockHash = hash;

  int left = text.length() ? TOPBAR_CLOCK_RIGHT - measureText(*gfx, text, TEXT_BODY) : TOPBAR_CLOCK_RIGHT;
  int clearLeft = topBarClockLeft ? min(left, topBarClockLeft) : left;
  if (clearLeft < TOPBAR_CLOCK_RIGHT) {
    gfx->fillRect(clearLeft, 1, TOPBAR_CLOCK_RIGHT - clearLeft + 1, TOPBAR_H - 2, COL_BG);
  }
  topBarClockLeft = text.length() ? left : 0;
  if (!text.length()) return;
  gfx->setTextDatum(TR_DATUM);
  gfx->setTextColor(COL_DIM, COL_BG);
  drawText(*gfx, text, TOPBAR_CLOCK_RIGHT, TOPBAR_BASELINE - 13, TEXT_BODY);
  gfx->setTextDatum(TL_DATUM);
}

void drawNavBar() {
  const int y = SCREEN_H - NAV_H;
  gfx->fillRect(0, y, SCREEN_W, NAV_H, COL_PANEL_ALT);
  gfx->drawFastHLine(0, y, SCREEN_W, COL_STROKE);

  const int count = navPageCount();
  const int btnW = SCREEN_W / count;

  // The current page is a pill tinted with the accent; the others are just labels.
  const uint16_t pill = tint(COL_ACCENT, COL_PANEL_ALT, 64);
  const int pillH = NAV_H - 18;
  uint8_t labelSize = TEXT_BODY;  // the small size when one label wouldn't fit its button
  for (int i = 0; i < count; i++) {
    if (measureText(*gfx, navPageName(navPageAt(i)), TEXT_BODY) > btnW - 12) labelSize = TEXT_CAPTION;
  }
  for (int i = 0; i < count; i++) {
    int bx = i * btnW;
    Page page = navPageAt(i);
    bool active = navPageActive(page);
    if (active) gfx->fillRoundRect(bx + 5, y + 9, btnW - 10, pillH, pillH / 2, pill);
    gfx->setTextDatum(MC_DATUM);
    gfx->setTextColor(active ? COL_ACCENT : COL_DIM, active ? pill : COL_PANEL_ALT);
    drawText(*gfx, navPageName(page), bx + btnW / 2, y + NAV_H / 2 + 1, labelSize);
  }

  gfx->setTextDatum(TL_DATUM);
}

bool spriteAllocFailed = false;
uint32_t spriteAllocFailures = 0;  // ever; lets a screenshot notice a card that was skipped

// Each card is drawn off-screen in a sprite that only exists while it is being
// drawn. (Keeping one 31 KB buffer for good left too little memory for a second
// TLS connection next to the printer's.) If memory is short, the sprite isn't
// made, spriteAllocFailed is set and the caller draws again later.
namespace {
int cardW = 0;  // the card being drawn
int cardH = 0;
}  // namespace

void beginSprite(TFT_eSprite& spr, int w, int h) {
  cardW = w;
  cardH = h;
  spr.setColorDepth(16);
  if (!spr.createSprite(w, h)) {
    spriteAllocFailed = true;
    spriteAllocFailures++;
    memTrace(TRACE_CARD, "card", w * h * 2);
    return;
  }
  spr.fillSprite(COL_BG);
}

int spriteCardW() { return cardW; }
int spriteCardH() { return cardH; }

void makeSpriteCard(TFT_eSprite& spr, int w, int h, bool accent) {
  beginSprite(spr, w, h);
  spr.fillRoundRect(0, 0, w, h, 10, COL_PANEL);
  spr.drawRoundRect(0, 0, w, h, 10, accent ? COL_ACCENT : COL_STROKE);
}

// When set, finished cards go here instead of onto the screen (used by the
// widget preview endpoint).
void (*spriteCaptureHook)(TFT_eSprite& spr) = nullptr;

void pushSpriteAndDelete(TFT_eSprite& spr, int x, int y) {
  if (!spr.created()) return;
  if (spriteCaptureHook) spriteCaptureHook(spr);
  else if (captureStrip) spr.pushToSprite(captureStrip, x, y, COL_BG);
  else spr.pushSprite(x, y, COL_BG);  // COL_BG corners are left transparent
  spr.deleteSprite();
}

void drawCleanSunIcon(TFT_eSprite& spr, int cx, int cy, uint16_t c) {
  spr.fillCircle(cx, cy, 4, c);
  spr.drawLine(cx, cy - 9, cx, cy - 7, c);
  spr.drawLine(cx, cy + 7, cx, cy + 9, c);
  spr.drawLine(cx - 9, cy, cx - 7, cy, c);
  spr.drawLine(cx + 7, cy, cx + 9, cy, c);
  spr.drawLine(cx - 6, cy - 6, cx - 5, cy - 5, c);
  spr.drawLine(cx + 5, cy - 5, cx + 6, cy - 6, c);
  spr.drawLine(cx - 6, cy + 6, cx - 5, cy + 5, c);
  spr.drawLine(cx + 5, cy + 5, cx + 6, cy + 6, c);
}

void drawMoonIcon(TFT_eSprite& spr, int cx, int cy, uint16_t c) {
  spr.fillCircle(cx, cy, 6, c);
  spr.fillCircle(cx + 4, cy - 2, 6, COL_PANEL);
}

int drawWrappedTextLimited(int x, int y, int maxW, const String& text, int font, uint16_t fg, uint16_t bg, int maxLines) {
  gfx->setTextDatum(TL_DATUM);
  gfx->setTextColor(fg, bg);

  const int lineH = textH(*gfx, font) + 2;
  String line = "";
  String word = "";
  int linesDrawn = 0;

  auto flushLine = [&]() {
    if (linesDrawn >= maxLines) return;
    if (line.length() > 0) drawText(*gfx, line, x, y, font);
    y += lineH;
    line = "";
    linesDrawn++;
  };

  auto placeWordOnEmptyLine = [&]() {
    if (word.length() == 0 || linesDrawn >= maxLines) return;

    while (measureText(*gfx, word, font) > maxW && word.length() > 1) {
      int cut = word.length();
      while (cut > 1 && measureText(*gfx, word.substring(0, cut), font) > maxW) cut--;
      if (linesDrawn >= maxLines) return;
      drawText(*gfx, word.substring(0, cut), x, y, font);
      y += lineH;
      linesDrawn++;
      word = word.substring(cut);
    }

    if (linesDrawn < maxLines) {
      line = word;
      word = "";
    }
  };

  auto flushWord = [&]() {
    if (word.length() == 0 || linesDrawn >= maxLines) return;

    if (line.length() == 0) {
      placeWordOnEmptyLine();
      return;
    }

    String candidate = line + " " + word;
    if (measureText(*gfx, candidate, font) <= maxW) {
      line = candidate;
      word = "";
      return;
    }

    flushLine();
    placeWordOnEmptyLine();
  };

  for (int i = 0; i < (int)text.length(); i++) {
    if (linesDrawn >= maxLines) break;
    char c = text[i];

    if (c == '\n') {
      flushWord();
      flushLine();
      continue;
    }

    if (c == ' ') {
      flushWord();
      continue;
    }

    word += c;
  }

  if (linesDrawn < maxLines) {
    flushWord();
    if (line.length() > 0) flushLine();
  }

  return y;
}
