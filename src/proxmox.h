// Proxmox VE status: node load, guests and storage, from the cluster API.
#pragma once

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
  char storage[24];    // the fullest storage on the node
  double storageUsed;
  double storageTotal;
};

PveStatus pveSnapshot();
void ensureProxmox();        // fetch task: polls every PROXMOX_INTERVAL_SEC
void proxmoxRefreshNow();
