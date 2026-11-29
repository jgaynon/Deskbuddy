// Definitions of the shared state declared in state.h.
#include "app.h"

const char* const FIRMWARE_BUILT = __DATE__ " " __TIME__;

TFT_eSPI tft;
TFT_eSprite sprClock = TFT_eSprite(&tft);
TFT_eSprite sprSmall = TFT_eSprite(&tft);
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen ts(TOUCH_CS_PIN);
WebServer server(80);
Preferences prefs;

float LAT = 52.5200f;
float LNG = 13.4050f;
String locationName = "Berlin";

uint16_t COL_BG        = 0x08A3;
uint16_t COL_PANEL     = 0x1106;
uint16_t COL_PANEL_ALT = 0x18C7;
uint16_t COL_STROKE    = 0x31EC;
uint16_t COL_TEXT      = 0xEF7D;
uint16_t COL_DIM       = 0x94B2;
uint16_t COL_ACCENT    = 0x5EFA;

String textColorKey = "standard";
String unitKey = "metric";
String regionFormatKey = "europe";
String clockFormatKey = "24";
String timezoneKey = "europe_central";
String notesText = "No notes yet.";
String buddyNickname = "";
HomeWidgetType homeWidgetSlots[HOME_SLOT_COUNT] = {
  HOME_WIDGET_WEEK,
  HOME_WIDGET_TIMER,
  HOME_WIDGET_RAIN,
  HOME_WIDGET_OUTDOOR
};
int timerPresetMin[6] = {1, 5, 10, 15, 25, 30};
bool flashModeEnabled = false;
int sleepIntervalMin = 10;
int sleepOffDelaySec = 60;
String devicePassword = "";

UsageRow usageRows[USAGE_MAX_ROWS];
int usageRowCount = 0;
unsigned long usageReceivedMs = 0;

Page currentPage = PAGE_HOME;
Page lastDrawnPage = (Page)-1;
unsigned long lastClockTick = 0;
unsigned long lastDataTick = 0;
bool pageDirty = true;
bool dataDirty = true;
bool notesDirty = true;

uint32_t cacheHomeSlots[HOME_SLOT_COUNT] = {0};
uint32_t cacheClock = 0;
uint32_t cacheFocusTimer = 0;
uint32_t cacheTimerMenu = 0;
uint32_t cacheTimerDone = 0;
uint32_t cacheTimerDoneCountdown = 0;
uint32_t cacheTimerDoneFlash = 0;
uint32_t lastWifiText = 0;
uint32_t lastSignalText = 0;
uint32_t lastIpText = 0;
uint32_t lastUptimeText = 0;
uint32_t lastTempText = 0;
uint32_t lastRainText = 0;
uint32_t lastUvText = 0;
uint32_t lastUvLevelText = 0;
uint32_t lastKpText = 0;
uint32_t lastKpLevelText = 0;
uint32_t lastWindText = 0;
uint32_t lastWindDirText = 0;
uint32_t lastNextSunLabel = 0;
uint32_t lastNextSunTime = 0;
uint32_t lastNotesText = 0;
uint32_t lastNetworkToggleText = 0;

bool focusMenuOpen = false;
bool focusTimerRunning = false;
bool focusTimerFinished = false;
unsigned long focusEndMs = 0;
unsigned long focusDurationSec = 0;
unsigned long focusRemainingSec = 0;
bool timerDoneDialogOpen = false;
unsigned long timerDoneDialogStartedMs = 0;

bool wifiEnabled = true;
bool wifiConnectInProgress = false;
unsigned long wifiConnectStartedMs = 0;
bool wifiWasConnected = false;
unsigned long lastWifiRetryMs = 0;
uint8_t wifiRetryCount = 0;
bool otaRunning = false;
bool mdnsRunning = false;

float tempC = NAN;
float tempMinC = NAN;
float tempMaxC = NAN;
float precipMm = NAN;
float windSpeedMs = NAN;
float windDirectionDeg = NAN;
float uvIndex = NAN;
time_t lastWeatherFetch = 0;
float kpIndex = NAN;
time_t lastKpFetch = 0;
int sunriseMin = -1;
int sunsetMin = -1;
time_t lastSyncTime = 0;

bool sleepDimmed = false;
bool sleepOff = false;
bool manualDimMode = false;
unsigned long lastInteractionMs = 0;
