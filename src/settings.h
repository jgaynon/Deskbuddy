// Settings: themes, text colours, time zones, the widget catalogue, screens,
// integrations and loading them from flash.
#pragma once

struct WidgetInfo {
  HomeWidgetType type;
  const char* key;
  const char* label;
  bool wide;  // takes a whole row
};
extern const WidgetInfo WIDGET_CATALOG[];
extern const size_t WIDGET_CATALOG_COUNT;

const WidgetInfo& widgetInfo(HomeWidgetType type);
const char* homeWidgetKey(HomeWidgetType type);
const char* homeWidgetLabel(HomeWidgetType type);
bool isWideWidget(HomeWidgetType type);
HomeWidgetType homeWidgetFromKey(const String& key);

void normalizeScreen(ScreenConfig& screen);
bool screenHasWidgets(int index);
String screenTitle(int index);
String screenCellsToText(const ScreenConfig& screen);
void screenCellsFromText(ScreenConfig& screen, const String& text);
void saveScreen(int index);
void loadScreens();

// What to call the chosen service, e.g. "Pi-hole" or "AdGuard".
const char* printerServiceName(uint8_t kind);
const char* serverServiceName(uint8_t kind);
const char* blockerServiceName(uint8_t kind);
const char* downloadsServiceName(uint8_t kind);

void loadIntegrations();
void saveIntegrations(const IntegrationConfig& cfg);
IntegrationConfig integrationsSnapshot();
const IntegrationConfig& fetchConfig();  // fetch task only
void lockData();    // take dataMutex
void unlockData();  // give dataMutex

const char* timezonePosixByKey(const String& key);
const char* timezoneLabelByKey(const String& key);
String sanitizeTimezoneKey(const String& key);
void applyDeviceTimezoneByKey(const String& key);
String sanitizeWindUnit(const String& key);
String sanitizeDateFormat(const String& key);
void appendTimezoneOptions(Print& page, const String& selectedKey);
void applyThemeByKey(const String& accentKey, const String& bgKey);
void applyTextColorByKey(const String& key);
void loadStoredSettings();
void resetDataCaches();
