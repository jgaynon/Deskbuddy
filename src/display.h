// Drawing primitives shared by all screens.
#pragma once

// Card layout shared by the widgets: where the label, the big value and the
// bottom line go, and the bottom line and bar of cards that end with a bar.
constexpr int CARD_RADIUS = 10;
constexpr int CARD_TITLE_Y = 7;       // font 2 label
constexpr int CARD_VALUE_Y = 25;      // font 4 value
constexpr int CARD_VALUE_Y_ALONE = 33; // font 4 value on a card with no bottom line
constexpr int CARD_DETAIL_Y = 48;     // font 2 bottom line (font 1 is drawn 4 px lower)
constexpr int CARD_DETAIL_BAR_Y = 45; // bottom line above a bar
constexpr int CARD_BAR_Y = 62;        // the bar at the bottom
constexpr int CARD_BAR_H = 4;

extern TFT_eSPI* gfx;               // the screen, or a screenshot strip
extern TFT_eSprite* captureStrip;   // set while a screenshot is taken
void drawCard(int x, int y, int w, int h, bool accent = false);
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
uint16_t tint(uint16_t fg, uint16_t bg, uint8_t alpha);  // fg mixed into bg, 0-255
String fitText(TFT_eSPI& g, const String& text, int font, int maxW);
int drawBigValue(TFT_eSprite& spr, const String& text, int x, int y, int maxW, uint16_t color);
void drawCardDetail(TFT_eSprite& spr, const String& text, int x, int y, int maxW, uint16_t color);
void drawCleanSunIcon(TFT_eSprite& spr, int cx, int cy, uint16_t c);
void drawMoonIcon(TFT_eSprite& spr, int cx, int cy, uint16_t c);
int drawWrappedTextLimited(int x, int y, int maxW, const String& text, int font, uint16_t fg, uint16_t bg, int maxLines);
