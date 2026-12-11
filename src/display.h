// Drawing primitives shared by all screens.
#pragma once

// Card layout shared by the widgets: where the label, the big value and the
// bottom line go, and the bottom line and bar of cards that end with a bar.
constexpr int CARD_RADIUS = 10;
constexpr int CARD_TITLE_Y = 9;       // every card's title: TEXT_CAPTION, dim, baseline 16
constexpr int CARD_VALUE_Y = 23;      // TEXT_VALUE value
constexpr int CARD_VALUE_Y_ALONE = 31; // TEXT_VALUE value on a card with no bottom line
constexpr int CARD_DETAIL_Y = 48;     // font 2 bottom line (font 1 is drawn 4 px lower)
constexpr int CARD_DETAIL_BAR_Y = 45; // bottom line above a bar (caption size, drawn 4 px lower)
constexpr int CARD_UNIT_DY = 6;       // a TEXT_BODY unit after a TEXT_VALUE value, on its baseline
constexpr int CARD_BAR_Y = 62;        // the bar at the bottom
constexpr int CARD_BAR_H = 4;
constexpr int CARD_ROW_Y = 20;        // two-row cards (Proxmox node, PC, AI usage): first row
constexpr int CARD_ROW_STEP = 23;     // ...and the second, each a TEXT_BODY line with a bar 17 px below

extern TFT_eSPI* gfx;               // the screen, or a screenshot strip
extern TFT_eSprite* captureStrip;   // set while a screenshot is taken
void drawCard(int x, int y, int w, int h, bool accent = false);
constexpr int LOGO_SIZE = 34;
bool logoSmileIsCyan();       // magenta, or cyan when the accent is magenta or pink
void drawLogo(int x, int y);  // the smiling screen, on COL_BG
void drawBackground();    // COL_BG and the background pattern, full screen
void updatePixelShift();  // burn-in protection; call from loop()
void drawTopBar(const String& title);
void updateTopBarClock(bool show);
void drawNavBar();
void beginSprite(TFT_eSprite& spr, int w, int h);  // make a w x h sprite, cleared to COL_BG
int spriteCardW();
int spriteCardH();
void makeSpriteCard(TFT_eSprite& spr, int w, int h, bool accent = false);
// Set when a sprite couldn't be created (memory is short, e.g. while every
// download runs at start-up). Callers clear it and draw again later.
extern bool spriteAllocFailed;
extern uint32_t spriteAllocFailures;
extern void (*spriteCaptureHook)(TFT_eSprite& spr);
void pushSpriteAndDelete(TFT_eSprite& spr, int x, int y);
// Text. All of it is drawn through these, in one of four anti-aliased sizes
// (src/ui_fonts.cpp). The sizes keep the numbers of the built-in fonts they
// replaced, and the text sits on the same baseline those did, so a layout made
// for font 2 works with TEXT_BODY.
constexpr uint8_t TEXT_CAPTION = 1;  // 12 px: small labels and scales
constexpr uint8_t TEXT_BODY = 2;     // 15 px: labels and most text
constexpr uint8_t TEXT_VALUE = 4;    // 24 px: big values and page titles
constexpr uint8_t TEXT_DISPLAY = 6;  // 46 px: the Energy price (digits, '.', '-', 'p' and ':' only)
void drawText(TFT_eSPI& g, const String& text, int x, int y, uint8_t size);
void drawTextCentre(TFT_eSPI& g, const String& text, int x, int y, uint8_t size);
int measureText(TFT_eSPI& g, const String& text, uint8_t size);
int textH(TFT_eSPI& g, uint8_t size);

uint16_t tint(uint16_t fg, uint16_t bg, uint8_t alpha);  // fg mixed into bg, 0-255
String fitText(TFT_eSPI& g, const String& text, uint8_t size, int maxW);
int drawBigValue(TFT_eSprite& spr, const String& text, int x, int y, int maxW, uint16_t color);
// size TEXT_CAPTION: always small (cards with a bar under the line).
void drawCardDetail(TFT_eSprite& spr, const String& text, int x, int y, int maxW, uint16_t color,
                    uint8_t size = TEXT_BODY);
void drawCleanSunIcon(TFT_eSprite& spr, int cx, int cy, uint16_t c);
void drawMoonIcon(TFT_eSprite& spr, int cx, int cy, uint16_t c);
int drawWrappedTextLimited(int x, int y, int maxW, const String& text, int font, uint16_t fg, uint16_t bg, int maxLines);
