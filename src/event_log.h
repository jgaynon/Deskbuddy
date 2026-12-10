// Event log: the last 40 things that happened (pop-ups, WiFi, restarts...),
// kept in RTC memory so it survives a restart and copied to flash so it
// survives a power cut, and the page that shows it (tap Status in the nav bar
// again, or the Uptime card).
#pragma once

enum EventKind : uint8_t { EV_INFO, EV_OK, EV_WARN, EV_ALERT };

constexpr int EVENT_LOG_SIZE = 40;
constexpr int EVENT_TEXT_LEN = 75;  // a pop-up's title, ": " and detail fit

struct EventEntry {
  uint32_t time;  // unix time; 0 = before the clock was set
  uint8_t kind;
  char text[EVENT_TEXT_LEN];
};

void eventLogBegin();  // in setup(): checks the saved log and records why the device restarted
void eventLogHousekeeping();  // from loop(): saves new events to flash, fills in missing times
void logEvent(EventKind kind, const char* fmt, ...);  // any task
int eventLogCount();
bool eventLogGet(int newestFirst, EventEntry& out);
uint32_t eventLogSaves();  // copies written to flash so far; 0 = none (or no room for them)

void drawLogPageFull();
void updateLogDynamic();
void eventLogPreview(bool on);  // example events, for /api/screen?overlay=log
bool handleLogTouch(int x, int y);
