// More homelab services: Scrutiny (disk health) and SABnzbd (downloads).
// Plain HTTP on the local network. Runs in the fetch task.
#pragma once

constexpr uint32_t SCRUTINY_INTERVAL_SEC = 10 * 60;
constexpr uint32_t DOWNLOADS_INTERVAL_SEC = 10;

struct DiskStatus {
  bool configured;
  bool ok;
  bool hasData;
  char problem[24];
  int count;            // drives (archived ones left out)
  int failing;          // drives Scrutiny marks as failed
  char failingNames[40];  // "sdb, sdk"
  int hottestC;         // -1 = unknown
  char hottestName[12];
};

struct DownloadsStatus {
  bool configured;      // address and API key are set
  bool ok;
  bool hasData;
  char problem[24];
  double downBps;       // bytes per second
  int queued;           // jobs in the queue
  long secondsLeft;     // -1 = unknown
  bool paused;
};

DiskStatus diskSnapshot();
DownloadsStatus downloadsSnapshot();
bool takeDiskAlert(char* title, size_t titleSize, char* detail, size_t detailSize);
void ensureScrutiny();
void ensureDownloads();
void homelabRefreshNow();
