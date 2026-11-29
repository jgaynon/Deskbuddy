// Settings: themes, text colours, time zones, the widget catalogue, loading from flash.
#pragma once

const char* homeWidgetKey(HomeWidgetType type);
const char* homeWidgetLabel(HomeWidgetType type);
HomeWidgetType homeWidgetFromKey(const String& key);
const char* homeSlotLabel(int slot);
const char* timezonePosixByKey(const String& key);
const char* timezoneLabelByKey(const String& key);
String sanitizeTimezoneKey(const String& key);
void applyDeviceTimezoneByKey(const String& key);
void appendTimezoneOptions(Print& page, const String& selectedKey);
void applyThemeByKey(const String& accentKey, const String& bgKey);
void applyTextColorByKey(const String& key);
void loadStoredSettings();
void resetDataCaches();
