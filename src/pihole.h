// Ad blocker (Pi-hole v6 or AdGuard Home) status: queries today, how many were blocked, and the last 24
// hours by the hour for the graph.
#pragma once

constexpr uint32_t PIHOLE_INTERVAL_SEC = 30;
constexpr uint32_t PIHOLE_HISTORY_INTERVAL_SEC = 10 * 60;
constexpr int PIHOLE_HISTORY = 24;  // hours

struct PiholeStatus {
  bool configured;   // the address is set (the password is optional)
  bool ok;           // the last poll worked
  bool hasData;
  char problem[24];
  bool blocking;     // ad blocking is on
  uint32_t total;    // queries in the last 24 hours
  uint32_t blocked;
  float percent;     // % blocked
  int clients;       // active clients
  uint32_t listed;   // domains on the block lists
  int historyCount;  // hourly, oldest first (AdGuard: daily when it keeps more than a day)
  uint16_t historyTotal[PIHOLE_HISTORY];
  uint16_t historyBlocked[PIHOLE_HISTORY];
};

PiholeStatus piholeSnapshot();
void ensurePihole();  // fetch task
void piholeRefreshNow();
