// Custom widgets: any number or short text, either fetched from a web address
// that answers with JSON (Home Assistant, Grafana, Prometheus, a script...) or
// sent to POST /api/custom.
#pragma once

constexpr int CUSTOM_COUNT = 4;       // HOME_WIDGET_CUSTOM_1 and the three after it
constexpr int CUSTOM_HISTORY = 120;   // one point per 30 s = 1 hour
constexpr unsigned long CUSTOM_SAMPLE_MS = 30UL * 1000UL;
constexpr uint8_t CUSTOM_DECIMALS_AUTO = 255;
constexpr uint32_t CUSTOM_DEFAULT_TTL_SEC = 60 * 60;  // a sent value is old after this

struct CustomConfig {
  char name[17];       // the card's title
  char unit[9];        // shown after the number, e.g. "W" or "kWh"
  char url[161];       // empty = the value is sent to /api/custom
  char path[65];       // where the value is in the reply, e.g. "data.0.value"
  char key[256];       // optional login for the address (see customAuthHeader)
  uint8_t decimals;    // CUSTOM_DECIMALS_AUTO or 0-3
  uint16_t everySec;   // how often to fetch
  float barMax;        // the number that fills the bar; 0 = no bar
};

struct CustomStatus {
  bool configured;    // has an address, or something was sent
  bool fetched;       // has an address
  bool ok;            // the last fetch worked, or the sent value is recent
  bool hasData;
  char problem[24];
  char name[17];
  char unit[9];
  bool numeric;
  float number;
  char text[24];      // what to show: the formatted number, or the text
  char detail[32];    // sent values only
  float percent;      // for the bar; -1 = no bar
};

CustomStatus customSnapshot(int index);
int customHistorySnapshot(int index, float* out);  // oldest first, NAN = gap; returns the length
String customWidgetLabel(int index);               // "Custom 1" or "Custom 1: Solar"

void customConfigSnapshot(int index, CustomConfig& out);  // big: keep it off the stack
void customApplyConfig(int index, const CustomConfig& cfg);
void loadCustomWidgets();
void saveCustomWidget(int index);

void ensureCustomWidgets();   // fetch task
void customRefreshNow();
void handleCustomPost();      // POST /api/custom
