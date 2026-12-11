// A server's load, guests and storage: from Proxmox VE (proxmox.cpp) or Glances
// (glances.cpp). The names say "pve" because Proxmox came first.
#pragma once

constexpr int PVE_MAX_STORAGES = 8;
constexpr int PVE_MAX_POOLS = 6;
struct PveStorage {
  char name[24];
  double used;   // bytes
  double total;
};

struct PveStatus {
  bool configured;
  bool ok;             // the last poll worked
  bool hasData;        // a poll has worked at least once
  char problem[24];
  char node[24];
  float cpu;           // 0..1
  double memUsed;      // bytes
  double memTotal;
  uint32_t uptimeSec;
  int guestsRunning;   // Proxmox: VMs and containers in the whole cluster, no templates. Glances: containers
  int guestsTotal;
  char storage[24];    // the storage chosen in the settings, else the fullest
  double storageUsed;
  double storageTotal;
  PveStorage storages[PVE_MAX_STORAGES];  // the node's storages, fullest first
  int storageCount;
  int zfsCount;       // ZFS pools on the node
  char zfsName[PVE_MAX_POOLS][24];
  char zfsHealth[PVE_MAX_POOLS][10];  // ONLINE, DEGRADED, FAULTED...
  bool zfsProblem;    // a pool isn't ONLINE
};

// The last hour of CPU and RAM use, one point per poll (every 30 s).
constexpr int PVE_HISTORY = 120;
struct PveHistory {
  int count;
  uint8_t cpu[PVE_HISTORY];  // %, oldest first; 255 = no data
  uint8_t mem[PVE_HISTORY];
};
void pveHistorySnapshot(PveHistory& out);
bool takePveAlert(char* title, size_t titleSize, char* detail, size_t detailSize);

PveStatus pveSnapshot();
bool glancesPoll(const IntegrationConfig& cfg, PveStatus& out, const char*& problem);  // fetch task
void ensureProxmox();        // fetch task: polls every PROXMOX_INTERVAL_SEC
void proxmoxRefreshNow();
