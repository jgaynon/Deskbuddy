// Home screen: clock card and the four configurable widget slots.
#pragma once

void getHomeSlotRect(int slot, int& x, int& y, int& w, int& h);
void appendHomeWidgetOptions(Print& page, const String& selectedKey);
void clearHomeSlotCaches();
void drawClockCardSprite(bool force = false);
void drawMetricSprite(int x, int y, int w, int h, const char* label, const String& value, uint32_t& cache, bool force = false, const String& detail = "");
void drawWeatherStyleMetricSprite(int x, int y, int w, int h, const char* label, const String& value, uint32_t& cache, bool force = false, const String& detail = "");
void drawSunEventWidget(int x, int y, int w, int h, uint32_t& cache, bool force = false);
void drawPlaceholderSprite(int x, int y, int w, int h, const char* label, uint32_t& cache, bool force = false);
void drawFocusTimerWidget(int x, int y, int w, int h, uint32_t& cache, bool force = false);
uint16_t usageBarColor(float percent);
void drawUsageBar(TFT_eSprite& spr, int x, int y, int w, int h, float percent, uint16_t color);
void drawUsageWidget(int x, int y, int w, int h, uint32_t& cache, bool force = false);
void drawMoonWidget(int x, int y, int w, int h, uint32_t& cache, bool force = false);
void drawHomeSlotWidget(int slot, bool force = false);
void drawWidget(HomeWidgetType type, int x, int y, int w, int h, uint32_t& cache, bool force = false);
