// Fixed settings: pins, layout, timings and the types shared across modules.
#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------------
// Network
// ---------------------------------------------------------------------------
// WiFi credentials are not stored in the code. On first boot (or after
// "Forget WiFi") Deskbuddy opens its own WiFi network called SETUP_AP_NAME.
constexpr const char* DEVICE_HOSTNAME = "deskbuddy";        // http://deskbuddy.local and OTA name
constexpr const char* SETUP_AP_NAME   = "Deskbuddy-Setup";  // setup network name
constexpr unsigned long SETUP_PORTAL_TIMEOUT_SEC = 180;
constexpr const char* OTA_USER = "admin";                   // username for the /update page

// The board is often mounted where its BOOT/RST buttons can't be reached, so a
// bad network update must not strand it. After an update the new firmware starts
// "pending": it is only marked good once it has rejoined WiFi and stayed up for
// OTA_CONFIRM_MS. If it crashes or reboots before then, the bootloader goes back
// to the previous firmware.
constexpr unsigned long OTA_CONFIRM_MS = 30000;

constexpr unsigned long WIFI_CONNECT_TIMEOUT_MS = 15000UL;
constexpr unsigned long WIFI_RETRY_INTERVAL_MS  = 60UL * 1000UL;

// ---------------------------------------------------------------------------
// Display and touch (ESP32-2432S028R "Cheap Yellow Display")
// ---------------------------------------------------------------------------
constexpr int ROT = 2;
constexpr bool INV = false;

constexpr int TOUCH_CS_PIN = 33;
constexpr int T_SCK  = 25;
constexpr int T_MISO = 39;
constexpr int T_MOSI = 32;

constexpr int TOUCH_X_MIN = 562;
constexpr int TOUCH_X_MAX = 3604;
constexpr int TOUCH_Y_MIN = 544;
constexpr int TOUCH_Y_MAX = 3720;
constexpr bool TOUCH_SWAP_XY = false;
constexpr bool TOUCH_FLIP_X  = false;
constexpr bool TOUCH_FLIP_Y  = false;

// GPIO 27 is on the board's CN1 extension connector. The original firmware
// drives it high at boot; kept so anything wired to it behaves as before.
constexpr int AUX_POWER_PIN = 27;

// ---------------------------------------------------------------------------
// Backlight and sleep
// ---------------------------------------------------------------------------
constexpr int BACKLIGHT_PIN = 21;  // same pin as TFT_BL in User_Setup.h
constexpr int BL_FULL = 255;
constexpr int BL_DIM  = 18;
constexpr int BL_OFF  = 0;
constexpr int FLASH_BL_LOW  = 20;
constexpr int FLASH_BL_HIGH = 255;

// ---------------------------------------------------------------------------
// Colours that don't change with the theme (RGB565)
// ---------------------------------------------------------------------------
constexpr uint16_t COL_GREEN  = 0x07E0;
constexpr uint16_t COL_YELLOW = 0xFFE0;
constexpr uint16_t COL_RED    = 0xF800;
constexpr uint16_t COL_BLUE   = 0x041F;
constexpr uint16_t COL_MOON   = 0xF79A;  // pale moonlight

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------
constexpr int SCREEN_W = 240;
constexpr int SCREEN_H = 320;
constexpr int TOPBAR_H = 34;
constexpr int NAV_H    = 44;

constexpr int HOME_GRID_Y1 = 120;
constexpr int HOME_GRID_Y2 = 198;
constexpr int HOME_WIDGET_H = 70;

constexpr int TIMER_MENU_X = 20;
constexpr int TIMER_MENU_Y = 68;
constexpr int TIMER_MENU_W = 200;
constexpr int TIMER_MENU_H = 194;
constexpr int TIMER_DONE_X = 26;
constexpr int TIMER_DONE_Y = 92;
constexpr int TIMER_DONE_W = 188;
constexpr int TIMER_DONE_H = 108;
constexpr int PAGE_ROW1_Y = 42;
constexpr int PAGE_ROW2_Y = 120;
constexpr int PAGE_ROW3_Y = 198;
constexpr int PAGE_WIDGET_H = HOME_WIDGET_H;

// ---------------------------------------------------------------------------
// Timings
// ---------------------------------------------------------------------------
constexpr unsigned long CLOCK_TICK_MS = 1000;
constexpr unsigned long DATA_TICK_MS  = 30UL * 1000UL;
constexpr unsigned long TIMER_DONE_DIALOG_MS = 60UL * 1000UL;
constexpr uint32_t WEATHER_INTERVAL_SEC = 10 * 60;
constexpr uint32_t KP_INTERVAL_SEC = 10 * 60;

// ---------------------------------------------------------------------------
// Shared types
// ---------------------------------------------------------------------------
enum Page {
  PAGE_HOME = 0,
  PAGE_WEATHER = 1,
  PAGE_NOTES = 2,
  PAGE_STATUS = 3
};

enum HomeWidgetType {
  HOME_WIDGET_WEEK = 0,
  HOME_WIDGET_TIMER,
  HOME_WIDGET_RAIN,
  HOME_WIDGET_OUTDOOR,
  HOME_WIDGET_KP,
  HOME_WIDGET_UV,
  HOME_WIDGET_WIND,
  HOME_WIDGET_SUN,
  HOME_WIDGET_AI,
  HOME_WIDGET_MOON
};

constexpr int HOME_SLOT_COUNT = 4;

// AI usage (pushed from a PC script to POST /api/usage). Each row is one
// service. percent is the main window (e.g. 5 hours), percent2 an optional
// second window (e.g. weekly). -1 = unknown.
constexpr int USAGE_MAX_ROWS = 2;
constexpr unsigned long USAGE_STALE_MS = 15UL * 60UL * 1000UL;
struct UsageRow {
  char label[10];
  float percent;
  float percent2;
  char text[7];
};
