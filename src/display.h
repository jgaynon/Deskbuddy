// Drawing primitives shared by all screens.
#pragma once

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
extern void (*spriteCaptureHook)(TFT_eSprite& spr);
void pushSpriteAndDelete(TFT_eSprite& spr, int x, int y);
void drawCleanSunIcon(TFT_eSprite& spr, int cx, int cy, uint16_t c);
void drawMoonIcon(TFT_eSprite& spr, int cx, int cy, uint16_t c);
int drawWrappedTextLimited(int x, int y, int maxW, const String& text, int font, uint16_t fg, uint16_t bg, int maxLines);
