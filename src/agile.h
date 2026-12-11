// Octopus Agile electricity prices (UK), from Octopus's public API. No account
// or key is needed: only the tariff's region.
#pragma once

constexpr const char* AGILE_DEFAULT_PRODUCT = "AGILE-24-10-01";
constexpr int AGILE_MAX_SLOTS = 100;  // half-hour slots: up to ~2 days ahead
constexpr uint32_t AGILE_INTERVAL_SEC = 10 * 60;
constexpr int AGILE_CHEAP_SLOTS = 4;  // "the cheapest two hours"

struct AgileSlot {
  time_t start;  // UTC
  float price;   // pence per kWh including VAT
};

struct AgileStatus {
  bool configured;
  bool ok;        // the last fetch worked
  bool hasData;
  char problem[24];
  int count;      // slots, oldest first, starting with the current one
  AgileSlot slots[AGILE_MAX_SLOTS];
};

void agileSnapshot(AgileStatus& out);

// The few numbers /api/info and the settings page need, without copying every slot.
struct AgileSummary {
  bool configured;
  bool ok;
  char problem[24];
  int count;
  float nowPrice;     // NAN = no price for now
  int carbonCount;
  char carbonProblem[24];
  int carbonNow;      // gCO2/kWh, -1 = unknown
};
AgileSummary agileSummary();
bool agileConfigured();
int agileSlotAt(const AgileStatus& s, time_t t);  // index of the slot containing t, or -1
int agileCheapestWindow(const AgileStatus& s, int from, float& average);  // first slot, or -1
uint16_t agilePriceColor(float pence);
String agilePriceText(float pence);  // "23.7p"
void ensureAgile();       // fetch task
void agileRefreshNow();
const char* agileRegionName(char region);

// Pop-ups about cheap electricity (agile_alerts.cpp).
void agileCheckAlerts(const AgileStatus& s, const IntegrationConfig& cfg, time_t now);  // fetch task, dataMutex held
bool takeAgileAlert(char* title, size_t titleSize, char* detail, size_t detailSize, EventKind& kind);  // from loop()
time_t agileCheapestStart();  // when the cheapest two hours start (or started); 0 = unknown

// Grid carbon intensity (National Grid ESO, carbonintensity.org.uk) for the
// same region as the Agile tariff: a forecast for each half hour of the next day.
constexpr int CARBON_MAX_SLOTS = 48;
constexpr uint32_t CARBON_INTERVAL_SEC = 30 * 60;

struct CarbonSlot {
  time_t start;       // UTC
  uint16_t forecast;  // gCO2 per kWh
  uint8_t index;      // 0 very low, 1 low, 2 moderate, 3 high, 4 very high
};

struct CarbonStatus {
  bool ok;
  bool hasData;
  char problem[24];
  int count;
  CarbonSlot slots[CARBON_MAX_SLOTS];
};

void carbonSnapshot(CarbonStatus& out);
int carbonSlotAt(const CarbonStatus& s, time_t t);
uint16_t carbonIndexColor(uint8_t index);
const char* carbonIndexName(uint8_t index);
