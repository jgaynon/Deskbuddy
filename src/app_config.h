// Fixed settings: pins, layout, timings and the types shared across modules.
#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------------
// Network
// ---------------------------------------------------------------------------
// WiFi credentials are not stored in the code. On first boot (or after
// "Forget WiFi") Ghostlight opens its own WiFi network called SETUP_AP_NAME.
constexpr const char* DEVICE_HOSTNAME = "ghostlight";        // http://ghostlight.local and OTA name
constexpr const char* SETUP_AP_NAME   = "Ghostlight-Setup";  // setup network name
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
constexpr int ALERT_X = 10;
constexpr int ALERT_Y = 92;
constexpr int ALERT_W = 220;
constexpr int ALERT_H = 108;
constexpr int PAGE_ROW1_Y = 42;
constexpr int PAGE_ROW2_Y = 120;
constexpr int PAGE_ROW3_Y = 198;
constexpr int PAGE_WIDGET_H = HOME_WIDGET_H;

// ---------------------------------------------------------------------------
// Timings
// ---------------------------------------------------------------------------
constexpr unsigned long CLOCK_TICK_MS = 1000;
constexpr unsigned long ALERT_DIALOG_MS = 60UL * 1000UL;
constexpr unsigned long PIXEL_SHIFT_MS = 3UL * 60UL * 1000UL;  // burn-in protection step
constexpr uint32_t PROXMOX_INTERVAL_SEC = 30;
constexpr uint32_t ZFS_INTERVAL_SEC = 5 * 60;
constexpr uint32_t WEATHER_INTERVAL_SEC = 10 * 60;
constexpr uint32_t KP_INTERVAL_SEC = 10 * 60;
constexpr uint32_t FETCH_RETRY_SEC = 20;  // after a failed request

// ---------------------------------------------------------------------------
// Shared types
// ---------------------------------------------------------------------------
// The pages behind the nav bar buttons, in button order.
enum Page {
  PAGE_HOME = 0,  // the widget screens
  PAGE_NOTES = 1,
  PAGE_STATUS = 2,
  PAGE_ENERGY = 3,  // only in the nav bar when Octopus Agile is set up
  PAGE_LOG = 4,     // the event log: Status tapped again (shares its nav button)
  PAGE_MUSIC = 5    // now playing: in the nav bar while the PC reports something playing
};
constexpr int NAV_MAX_BUTTONS = 5;

enum HomeWidgetType {
  HOME_WIDGET_NONE = 0,
  HOME_WIDGET_CLOCK,        // full width
  HOME_WIDGET_WEEK,
  HOME_WIDGET_TIMER,
  HOME_WIDGET_RAIN,
  HOME_WIDGET_OUTDOOR,
  HOME_WIDGET_KP,
  HOME_WIDGET_UV,
  HOME_WIDGET_WIND,
  HOME_WIDGET_SUN,
  HOME_WIDGET_AI,
  HOME_WIDGET_MOON,
  HOME_WIDGET_PRINTER,
  HOME_WIDGET_PRINTER_WIDE, // full width
  HOME_WIDGET_PVE_NODE,
  HOME_WIDGET_PVE_GUESTS,
  HOME_WIDGET_PVE_STORAGE,
  HOME_WIDGET_PVE_STORAGE_WIDE,  // full width
  HOME_WIDGET_PC,
  HOME_WIDGET_PIHOLE,
  HOME_WIDGET_DISKS,
  HOME_WIDGET_DOWNLOADS
};

// Widget screens: each has 3 rows of 2 cells. A full-width widget in a row's
// left cell takes the whole row (the right cell is then ignored).
constexpr int SCREEN_COUNT = 4;
constexpr int CELLS_PER_SCREEN = 6;
constexpr int SCREEN_ROW_GAP = 78;  // PAGE_ROW1_Y, PAGE_ROW2_Y, PAGE_ROW3_Y
struct ScreenConfig {
  char name[17];  // shown in the top bar; empty = default name
  HomeWidgetType cells[CELLS_PER_SCREEN];
};

// Connections to other devices on the network. Secrets never leave the device:
// the settings page only shows whether they are set.
constexpr int8_t AGILE_BELOW_OFF = -100;
struct IntegrationConfig {
  char pveHost[64];     // Proxmox VE, e.g. 192.168.1.10 or pve.lan:8006
  char pveNode[32];     // optional; empty = first node
  char pveTokenId[64];  // e.g. root@pam!ghostlight
  char pveSecret[64];   // the token's UUID
  char pveStorage[24];  // storage for the small widget; empty = the fullest
  char bblHost[40];     // Bambu Lab printer IP address
  char bblSerial[24];
  char bblCode[16];     // LAN access code (shown on the printer)
  char agileRegion[2];  // Octopus Agile region letter A-P; empty = off
  char agileProduct[28];  // empty = AGILE_DEFAULT_PRODUCT
  bool agileAlerts;       // pop up about the cheapest two hours
  int8_t agileAlertBelow;  // pop up at this price or less, pence; AGILE_BELOW_OFF = don't
  uint8_t agileQuietFrom;  // no price pop-ups from this hour...
  uint8_t agileQuietTo;    // ...until this one; the same = no quiet hours
  char piholeHost[64];    // Pi-hole address, e.g. 192.168.1.2; empty = off
  char piholePassword[64];  // optional: Pi-hole password or app password
  char scrutinyHost[64];  // Scrutiny web address, e.g. 192.168.1.20:8080
  char sabHost[64];       // SABnzbd address, e.g. 192.168.1.30:8080
  char sabKey[48];        // SABnzbd API key
};

// Hourly weather for the graphs: 24 hours back, the current hour and 11 ahead.
constexpr int WEATHER_PAST_HOURS = 24;
constexpr int WEATHER_HOURS = 36;
struct WeatherHistory {
  int count;
  int nowIndex;  // the current hour, -1 = unknown
  float temp[WEATHER_HOURS];  // C
  float rain[WEATHER_HOURS];  // mm
  float wind[WEATHER_HOURS];  // m/s
  float uv[WEATHER_HOURS];
};
constexpr int KP_HISTORY = 16;  // 48 hours of 3-hour Kp values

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
