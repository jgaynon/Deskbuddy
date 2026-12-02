// Event log: the last 40 things that happened (pop-ups, WiFi, restarts...),
// kept in RTC memory so it survives a restart (not a power cut), and the page
// that shows it (tap Status in the nav bar again, or the Uptime card).
#pragma once

enum EventKind : uint8_t { EV_INFO, EV_OK, EV_WARN, EV_ALERT };

constexpr int EVENT_LOG_SIZE = 40;
constexpr int EVENT_TEXT_LEN = 52;

struct EventEntry {
  uint32_t time;  // unix time; 0 = before the clock was set
  uint8_t kind;
  char text[EVENT_TEXT_LEN];
};

void eventLogBegin();  // in setup(): checks the saved log and records why the device restarted
void logEvent(EventKind kind, const char* fmt, ...);  // any task
int eventLogCount();
bool eventLogGet(int newestFirst, EventEntry& out);
uint32_t eventLogVersion();  // goes up with every new event

void drawLogPageFull();
void updateLogDynamic();
bool handleLogTouch(int x, int y);
