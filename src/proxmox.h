// Proxmox VE status: node load, guests and storage, from the cluster API.
#pragma once

constexpr int PVE_MAX_STORAGES = 8;
struct PveStorage {
  char name[24];
  double used;   // bytes
  double total;
};

struct PveStatus {
  bool configured;     // host, token ID and secret are set
  bool ok;             // the last poll worked
  bool hasData;        // a poll has worked at least once
  char problem[24];
  char node[24];
  float cpu;           // 0..1
  double memUsed;      // bytes
  double memTotal;
  uint32_t uptimeSec;
  int guestsRunning;   // VMs and containers, templates excluded, whole cluster
  int guestsTotal;
  char storage[24];    // the storage chosen in the settings, else the fullest
  double storageUsed;
  double storageTotal;
  PveStorage storages[PVE_MAX_STORAGES];  // the node's storages, fullest first
  int storageCount;
};

PveStatus pveSnapshot();
void ensureProxmox();        // fetch task: polls every PROXMOX_INTERVAL_SEC
void proxmoxRefreshNow();
