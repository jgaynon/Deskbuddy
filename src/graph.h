// History graphs: tapping a widget that has one switches it between its normal
// look and a small graph of its recent (and for weather, upcoming) values.
#pragma once

bool widgetHasGraph(HomeWidgetType type);
bool isGraphCell(int screen, int cell);
void toggleGraphCell(int screen, int cell);
void drawGraphWidget(HomeWidgetType type, int x, int y, int w, int h, uint32_t& cache, bool force);

// Plot helpers. NAN values leave a gap. Points after dimFrom (an index, or -1
// for none) are drawn in dimColor, e.g. a forecast after "now".
void plotLine(TFT_eSprite& spr, int x, int y, int w, int h, const float* values, int count, float lo, float hi,
              uint16_t color, int dimFrom = -1, uint16_t dimColor = 0);
void plotBars(TFT_eSprite& spr, int x, int y, int w, int h, const float* values, int count, float lo, float hi,
              uint16_t (*colorOf)(float value), int dimFrom = -1, uint16_t dimColor = 0);
int plotValueY(float value, float lo, float hi, int y, int h);
uint32_t hashBytes(const void* data, size_t size, uint32_t seed = 2166136261u);
