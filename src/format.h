// Text helpers: formatting time, weather values and status text for the screen and web page.
#pragma once

int ymdFromLocal(time_t t);
int minutesFromLocalEpoch(time_t t);
int minutesNowLocal();
String wifiStatusText();
String signalText();
String ipText();
bool use12HourClock();
String formatClockParts(const struct tm& tmValue, bool withSeconds);
String formatDateParts(const struct tm& tmValue);
String formatDayMonth(const struct tm& tmValue);  // without the year
String formatMinuteOfDay(int minOfDay);
String formatTimeOfDay(time_t t);  // local time
String tempText();
String formatDisplayTemp(float value);
String tempRangeText();
String rainText();
String windText();
float windInUnit(float metresPerSecond);  // in the chosen unit
String windDirectionText();
String kpText();
String kpLevelText();
String uvText();
String uvLevelText();
uint16_t statusColor();
String uptimeText();
String nextSunLabel();
String nextSunTimeText();
String htmlEscape(const String& s);
String cssColorFrom565(uint16_t color);
String accentPreviewCss(const String& key);
String themePreviewCss(const String& key);
String formatTimerClock(unsigned long totalSec);
String focusHintText();
String formatElapsedText(unsigned long totalSec);
String lastSyncText();
String weekNumberText();
String alertCountdownText();
uint32_t textHash(const String& s);
