// Drawing primitives shared by all screens.
#include "app.h"

// =========================================================
// DRAW HELPERS
// =========================================================
void drawCard(int x, int y, int w, int h, bool accent) {
  tft.fillRoundRect(x, y, w, h, 10, COL_PANEL);
  tft.drawRoundRect(x, y, w, h, 10, accent ? COL_ACCENT : COL_STROKE);
}

namespace {
// The compact clock sits right of the title, left of the sleep button.
const int TOPBAR_CLOCK_RIGHT = SCREEN_W - 25 - 6 - 8;
int topBarTitleRight = 0;     // where the title text ends
int topBarClockLeft = 0;      // left edge of the clock last drawn (0 = none)
uint32_t topBarClockHash = 0;
}  // namespace

void drawTopBar(const String& title) {
  tft.fillRect(0, 0, SCREEN_W, TOPBAR_H, COL_PANEL_ALT);
  tft.drawFastHLine(0, TOPBAR_H - 1, SCREEN_W, COL_STROKE);

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COL_TEXT, COL_PANEL_ALT);
  tft.drawString(title, 10, 9, 2);
  topBarTitleRight = 10 + tft.textWidth(title, 2);
  topBarClockLeft = 0;
  topBarClockHash = 0;

  const int bs = 25;
  const int bx = SCREEN_W - bs - 6;
  const int by = 4;

  uint16_t bg = (sleepDimmed || sleepOff) ? COL_ACCENT : COL_PANEL;
  uint16_t fg = (sleepDimmed || sleepOff) ? TFT_BLACK : COL_TEXT;

  tft.fillRoundRect(bx, by, bs, bs, 7, bg);
  tft.drawRoundRect(bx, by, bs, bs, 7, COL_ACCENT);

  const int cx = bx + 12;
  const int cy = by + 12;

  tft.drawCircle(cx, cy + 1, 6, fg);
  tft.drawFastHLine(cx - 4, cy - 5, 9, bg);
  tft.drawFastVLine(cx, cy - 7, 6, fg);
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
    if (TOPBAR_CLOCK_RIGHT - tft.textWidth(text, 2) < topBarTitleRight + 10) text = "";
  }
  uint32_t hash = textHash(text + "|" + String(COL_ACCENT) + "|" + String(COL_PANEL_ALT));
  if (hash == topBarClockHash) return;
  topBarClockHash = hash;

  int left = text.length() ? TOPBAR_CLOCK_RIGHT - tft.textWidth(text, 2) : TOPBAR_CLOCK_RIGHT;
  int clearLeft = topBarClockLeft ? min(left, topBarClockLeft) : left;
  if (clearLeft < TOPBAR_CLOCK_RIGHT) {
    tft.fillRect(clearLeft, 1, TOPBAR_CLOCK_RIGHT - clearLeft + 1, TOPBAR_H - 2, COL_PANEL_ALT);
  }
  topBarClockLeft = text.length() ? left : 0;
  if (!text.length()) return;
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(COL_ACCENT, COL_PANEL_ALT);
  tft.drawString(text, TOPBAR_CLOCK_RIGHT, 9, 2);
  tft.setTextDatum(TL_DATUM);
}

void drawNavBar() {
  const int y = SCREEN_H - NAV_H;
  tft.fillRect(0, y, SCREEN_W, NAV_H, COL_PANEL_ALT);
  tft.drawFastHLine(0, y, SCREEN_W, COL_STROKE);

  const int count = navPageCount();
  const int btnW = SCREEN_W / count;

  for (int i = 0; i < count; i++) {
    int bx = i * btnW;
    Page page = navPageAt(i);
    bool active = currentPage == page;

    uint16_t bg = active ? COL_ACCENT : COL_PANEL;
    uint16_t fg = active ? TFT_BLACK : COL_TEXT;

    tft.fillRoundRect(bx + 4, y + 6, btnW - 8, NAV_H - 12, 8, bg);
    tft.drawRoundRect(bx + 4, y + 6, btnW - 8, NAV_H - 12, 8, active ? COL_ACCENT : COL_STROKE);

    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(fg, bg);
    tft.drawString(navPageName(page), bx + btnW / 2, y + NAV_H / 2, 1);
  }

  tft.setTextDatum(TL_DATUM);
}

bool spriteAllocFailed = false;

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
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(fg, bg);

  const int lineH = tft.fontHeight(font) + 2;
  String line = "";
  String word = "";
  int linesDrawn = 0;

  auto flushLine = [&]() {
    if (linesDrawn >= maxLines) return;
    if (line.length() > 0) tft.drawString(line, x, y, font);
    y += lineH;
    line = "";
    linesDrawn++;
  };

  auto placeWordOnEmptyLine = [&]() {
    if (word.length() == 0 || linesDrawn >= maxLines) return;

    while (tft.textWidth(word, font) > maxW && word.length() > 1) {
      int cut = word.length();
      while (cut > 1 && tft.textWidth(word.substring(0, cut), font) > maxW) cut--;
      if (linesDrawn >= maxLines) return;
      tft.drawString(word.substring(0, cut), x, y, font);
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
    if (tft.textWidth(candidate, font) <= maxW) {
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
