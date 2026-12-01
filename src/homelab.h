// More homelab services: Scrutiny (disk health) and SABnzbd (downloads).
// Plain HTTP on the local network. Runs in the fetch task.
#pragma once

constexpr uint32_t SCRUTINY_INTERVAL_SEC = 10 * 60;
constexpr uint32_t DOWNLOADS_INTERVAL_SEC = 10;
constexpr float DOWNLOADS_LOW_DISK_GB = 20.0f;  // warn when the completed folder has less free
constexpr uint32_t DOWNLOADS_FAILED_CHECK_SEC = 2 * 60;  // how often SABnzbd's history is checked
constexpr int DOWNLOADS_HISTORY = 120;                    // speed history: one point per 30 s = 1 hour
constexpr unsigned long DOWNLOADS_SAMPLE_MS = 30UL * 1000UL;
constexpr uint16_t DOWNLOADS_NO_DATA = 0xFFFF;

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
  float mbLeft;         // still to download, whole queue
  float diskFreeGb;     // free space for completed downloads, -1 = unknown
  int jobPercent;       // the downloading job's progress, -1 = unknown
};

DiskStatus diskSnapshot();
DownloadsStatus downloadsSnapshot();
// Copies the speed history (tenths of MB/s, oldest first, DOWNLOADS_NO_DATA = gap) and returns its length.
int downloadsHistorySnapshot(uint16_t* out);
long downloadsNewestFailedAt();  // unix time of the newest failed download seen; 0 = none, -1 = not checked
bool takeDownloadAlert(char* title, size_t titleSize, char* detail, size_t detailSize);
bool takeDiskAlert(char* title, size_t titleSize, char* detail, size_t detailSize);
void ensureScrutiny();
void ensureDownloads();
void homelabRefreshNow();
