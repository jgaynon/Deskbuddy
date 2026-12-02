// Screensaver (see screensaver.h). The screen is a grid of character cells;
// each column has a falling "head" leaving a trail that fades out. Only the
// cells that change are redrawn, so a frame costs a few dozen small glyphs.
#include "app.h"

bool screensaverActive = false;
int screensaverMin = 0;

namespace {

constexpr int CELL_W = 12;
constexpr int CELL_H = 14;
constexpr int COLS = SCREEN_W / CELL_W;   // 20
constexpr int ROWS = SCREEN_H / CELL_H;   // 22
constexpr int TOP_LEVEL = 9;              // the head
constexpr unsigned long FRAME_MS = 60;
const char CHARS[] = "0123456789ABCDEF<>/\\|=+*#:;";

struct Column {
  int head;        // row of the head; may be above the screen (negative)
  uint8_t speed;   // frames per row
  uint8_t tick;
  uint8_t length;  // trail length in rows
};

Column columns[COLS];
uint8_t level[COLS][ROWS];   // 0 = empty, TOP_LEVEL = head
char glyph[COLS][ROWS];
bool dirty[COLS][ROWS];
unsigned long lastFrameMs = 0;
uint8_t frame = 0;

char randomChar() {
  return CHARS[random(sizeof(CHARS) - 1)];
}

void resetColumn(Column& c, bool anywhere) {
  c.head = anywhere ? random(-ROWS, ROWS) : -(int)random(1, ROWS);
  c.speed = random(1, 4);
  c.tick = 0;
  c.length = random(6, 15);
}

uint16_t cellColor(uint8_t lvl) {
  if (lvl >= TOP_LEVEL) return tint(TFT_WHITE, COL_ACCENT, 150);
  return tint(COL_ACCENT, COL_BG, 40 + lvl * 24);
}

void drawCell(int c, int r) {
  int x = c * CELL_W, y = r * CELL_H;
  gfx->fillRect(x, y, CELL_W, CELL_H, COL_BG);
  if (!level[c][r]) return;
  gfx->setTextColor(cellColor(level[c][r]), COL_BG);
  char s[2] = {glyph[c][r], 0};
  drawText(*gfx, s, x + CELL_W / 2, y + 1, TEXT_CAPTION);
}

// One step of the simulation: heads move, trails fade, a few characters change.
void step() {
  frame++;
  for (int c = 0; c < COLS; c++) {
    Column& col = columns[c];
    if (++col.tick >= col.speed) {
      col.tick = 0;
      col.head++;
      if (col.head >= 0 && col.head < ROWS) {
        level[c][col.head] = TOP_LEVEL;
        glyph[c][col.head] = randomChar();
        dirty[c][col.head] = true;
      }
      // Fade the trail evenly over its length.
      for (int r = max(0, col.head - col.length - 1); r < min(ROWS, col.head); r++) {
        uint8_t target = (uint8_t)max(0, (int)(TOP_LEVEL - 1) - (col.head - 1 - r) * (TOP_LEVEL - 1) / col.length);
        if (level[c][r] != target) {
          level[c][r] = target;
          dirty[c][r] = true;
        }
      }
      if (col.head - col.length > ROWS) resetColumn(col, false);
    }
  }
  for (int i = 0; i < 3; i++) {  // a little flicker in the trails
    int c = random(COLS), r = random(ROWS);
    if (level[c][r] > 0 && level[c][r] < TOP_LEVEL) {
      glyph[c][r] = randomChar();
      dirty[c][r] = true;
    }
  }
}

void begin() {
  memset(level, 0, sizeof(level));
  memset(dirty, 0, sizeof(dirty));
  for (Column& c : columns) resetColumn(c, false);
}

}  // namespace

void maybeStartScreensaver() {
  if (screensaverActive || screensaverMin <= 0) return;
  if (sleepOff || focusMenuOpen || alertDialogOpen) return;
  if (millis() - lastInteractionMs < (unsigned long)screensaverMin * 60000UL) return;
  screensaverActive = true;
  begin();
  tft.fillScreen(COL_BG);
}

void screensaverFrame() {
  if (!screensaverActive || sleepOff) return;  // nothing to see with the backlight off
  if (millis() - lastFrameMs < FRAME_MS) return;
  lastFrameMs = millis();
  step();
  gfx->setTextDatum(TC_DATUM);
  for (int c = 0; c < COLS; c++) {
    for (int r = 0; r < ROWS; r++) {
      if (!dirty[c][r]) continue;
      dirty[c][r] = false;
      drawCell(c, r);
    }
  }
  gfx->setTextDatum(TL_DATUM);
}

void screensaverStop() {
  if (!screensaverActive) return;
  screensaverActive = false;
  pageDirty = true;
}

void screensaverPreview() {
  randomSeed(42);  // the same frame for every strip of the screenshot
  begin();
  for (Column& c : columns) resetColumn(c, true);
  for (int i = 0; i < 40; i++) step();
  gfx->fillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  gfx->setTextDatum(TC_DATUM);
  for (int c = 0; c < COLS; c++) {
    for (int r = 0; r < ROWS; r++) {
      if (level[c][r]) drawCell(c, r);
      dirty[c][r] = false;
    }
  }
  gfx->setTextDatum(TL_DATUM);
  randomSeed(esp_random());
}
