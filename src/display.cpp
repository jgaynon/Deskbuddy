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

uint16_t tint(uint16_t fg, uint16_t bg, uint8_t alpha) {
  return tft.alphaBlend(alpha, fg, bg);
}

// Shortens text with ".." until it fits in maxW pixels.
String fitText(TFT_eSPI& g, const String& text, int font, int maxW) {
  if (g.textWidth(text, font) <= maxW) return text;
  String cut = text;
  while (cut.length() > 1 && g.textWidth(cut + "..", font) > maxW) cut.remove(cut.length() - 1);
  return cut + "..";
}

// A card's big value: font 4 when it fits, otherwise the smaller font 2.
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

// A card's bottom line: font 2 when it fits in maxW, otherwise font 1
// (shortened if need be). y is where font 2 goes; uses the current datum.
void drawCardDetail(TFT_eSprite& spr, const String& text, int x, int y, int maxW, uint16_t color) {
  if (!text.length()) return;
  spr.setTextColor(color, COL_PANEL);
  if (spr.textWidth(text, 2) <= maxW) spr.drawString(text, x, y, 2);
  else spr.drawString(fitText(spr, text, 1, maxW), x, y + 4, 1);
}

namespace {
// The compact clock sits right of the title, left of the sleep button.
const int TOPBAR_CLOCK_RIGHT = SCREEN_W - 37;
const int TOPBAR_CLOCK_GAP = 8;  // between the title and the clock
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
  int clockW = max(gfx->textWidth(use12HourClock() ? "00:00 AM" : "00:00", 2),
                   gfx->textWidth(use12HourClock() ? "00:00 PM" : "00:00", 2));
  int font = 10 + gfx->textWidth(title, 4) + TOPBAR_CLOCK_GAP + clockW <= TOPBAR_CLOCK_RIGHT ? 4 : 2;
  String shown = fitText(*gfx, title, font, TOPBAR_CLOCK_RIGHT - 10);
  gfx->drawString(shown, 10, font == 4 ? 7 : 12, font);
  topBarTitleRight = 10 + gfx->textWidth(shown, font);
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
    if (TOPBAR_CLOCK_RIGHT - gfx->textWidth(text, 2) < topBarTitleRight + TOPBAR_CLOCK_GAP) text = "";
  }
  uint32_t hash = textHash(text + "|" + String(COL_DIM) + "|" + String(COL_BG));
  if (hash == topBarClockHash) return;
  topBarClockHash = hash;

  int left = text.length() ? TOPBAR_CLOCK_RIGHT - gfx->textWidth(text, 2) : TOPBAR_CLOCK_RIGHT;
  int clearLeft = topBarClockLeft ? min(left, topBarClockLeft) : left;
  if (clearLeft < TOPBAR_CLOCK_RIGHT) {
    gfx->fillRect(clearLeft, 1, TOPBAR_CLOCK_RIGHT - clearLeft + 1, TOPBAR_H - 2, COL_BG);
  }
  topBarClockLeft = text.length() ? left : 0;
  if (!text.length()) return;
  gfx->setTextDatum(TR_DATUM);
  gfx->setTextColor(COL_DIM, COL_BG);
  gfx->drawString(text, TOPBAR_CLOCK_RIGHT, 12, 2);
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
  for (int i = 0; i < count; i++) {
    int bx = i * btnW;
    Page page = navPageAt(i);
    bool active = currentPage == page;
    if (active) gfx->fillRoundRect(bx + 5, y + 9, btnW - 10, pillH, pillH / 2, pill);
    gfx->setTextDatum(MC_DATUM);
    gfx->setTextColor(active ? COL_ACCENT : COL_DIM, active ? pill : COL_PANEL_ALT);
    gfx->drawString(navPageName(page), bx + btnW / 2, y + NAV_H / 2 + 1, 2);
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

  const int lineH = gfx->fontHeight(font) + 2;
  String line = "";
  String word = "";
  int linesDrawn = 0;

  auto flushLine = [&]() {
    if (linesDrawn >= maxLines) return;
    if (line.length() > 0) gfx->drawString(line, x, y, font);
    y += lineH;
    line = "";
    linesDrawn++;
  };

  auto placeWordOnEmptyLine = [&]() {
    if (word.length() == 0 || linesDrawn >= maxLines) return;

    while (gfx->textWidth(word, font) > maxW && word.length() > 1) {
      int cut = word.length();
      while (cut > 1 && gfx->textWidth(word.substring(0, cut), font) > maxW) cut--;
      if (linesDrawn >= maxLines) return;
      gfx->drawString(word.substring(0, cut), x, y, font);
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
    if (gfx->textWidth(candidate, font) <= maxW) {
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
