// A server's load, guests and storage. This file asks Proxmox VE's cluster API;
// glances.cpp asks Glances. The history and the widgets are the same for both.
//
// One request covers everything: GET /api2/json/cluster/resources lists every
// node, VM, container and storage with its usage. It needs an API token with
// read access, e.g. a token for a user with the PVEAuditor role on "/".
// Runs in the fetch task.
#include "app.h"

namespace {

PveStatus status = {};  // guarded by dataMutex
PveHistory history = {};  // guarded by dataMutex
volatile bool refreshRequested = true;
unsigned long lastPollMs = 0;
unsigned long lastZfsMs = 0;
uint8_t activeKind = SERVER_PROXMOX;  // fetch task only

// ZFS pools, kept between polls (fetched less often than the rest).
struct ZfsState {
  int count;
  char name[PVE_MAX_POOLS][24];
  char health[PVE_MAX_POOLS][10];
};
ZfsState zfs = {};  // fetch task only
bool alertPending = false;  // guarded by dataMutex
char alertTitle_[24];
char alertDetail_[48];

// "https://pve.lan:8006/" -> "pve.lan:8006"; adds the default port 8006.
void normalizeHost(const char* in, char* out, size_t size) {
  if (strncmp(in, "https://", 8) == 0) in += 8;
  else if (strncmp(in, "http://", 7) == 0) in += 7;
  strlcpy(out, in, size);
  size_t len = strlen(out);
  while (len && out[len - 1] == '/') out[--len] = 0;
  if (!strchr(out, ':')) strlcat(out, ":8006", size);
}

const char* problemForCode(int code) {
  if (code == 401) return "Token refused";
  if (code == 403) return "No permission";
  if (code == HTTP_JSON_BAD_REPLY) return "Bad reply";
  if (code < 0) return "Server offline";
  return "Server error";
}

void appendHistory(uint8_t cpu, uint8_t mem);

void storeProblem(const char* text) {
  appendHistory(255, 255);
  lockData();
  if (status.ok) logEvent(EV_WARN, "%s offline: %s", serverServiceName(activeKind), text);
  status.ok = false;
  strlcpy(status.problem, text, sizeof(status.problem));
  unlockData();
}

uint8_t percentByte(double v) {
  return isnan(v) ? 255 : (uint8_t)constrain((int)lround(v), 0, 100);
}

// One history point per poll (every 30 s); a failed poll leaves a gap.
void appendHistory(uint8_t cpu, uint8_t mem) {
  lockData();
  if (history.count == PVE_HISTORY) {
    memmove(history.cpu, history.cpu + 1, PVE_HISTORY - 1);
    memmove(history.mem, history.mem + 1, PVE_HISTORY - 1);
    history.count--;
  }
  history.cpu[history.count] = cpu;
  history.mem[history.count] = mem;
  history.count++;
  unlockData();
}

// Pool health. A pool that goes from ONLINE (or unknown, at start-up) to
// anything else raises a pop-up.
void fetchZfs(const char* host, const char* auth, const char* node) {
  char url[160];
  snprintf(url, sizeof(url), "https://%s/api2/json/nodes/%s/disks/zfs", host, node);
  JsonDocument filter;
  filter["data"][0]["name"] = true;
  filter["data"][0]["health"] = true;
  JsonDocument doc;
  if (httpGetJson(url, doc, auth, &filter) != HTTP_CODE_OK) return;

  ZfsState next = {};
  for (JsonObjectConst p : doc["data"].as<JsonArrayConst>()) {
    if (next.count >= PVE_MAX_POOLS) break;
    strlcpy(next.name[next.count], p["name"] | "?", sizeof(next.name[0]));
    strlcpy(next.health[next.count], p["health"] | "?", sizeof(next.health[0]));
    next.count++;
  }
  for (int i = 0; i < next.count; i++) {
    if (strcmp(next.health[i], "ONLINE") == 0) continue;
    bool wasOnline = true;  // unknown before counts as fine, so start-up still warns
    for (int j = 0; j < zfs.count; j++) {
      if (strcmp(zfs.name[j], next.name[i]) == 0) wasOnline = strcmp(zfs.health[j], "ONLINE") == 0;
    }
    if (!wasOnline) continue;
    lockData();
    snprintf(alertTitle_, sizeof(alertTitle_), "ZFS pool %s", next.health[i]);
    snprintf(alertDetail_, sizeof(alertDetail_), "%s on %s", next.name[i], node);
    alertPending = true;
    unlockData();
  }
  zfs = next;
}

void copyZfs(PveStatus& s) {
  s.zfsCount = zfs.count;
  s.zfsProblem = false;
  for (int i = 0; i < zfs.count; i++) {
    strlcpy(s.zfsName[i], zfs.name[i], sizeof(s.zfsName[i]));
    strlcpy(s.zfsHealth[i], zfs.health[i], sizeof(s.zfsHealth[i]));
    if (strcmp(zfs.health[i], "ONLINE") != 0) s.zfsProblem = true;
  }
}

bool proxmoxPoll(const IntegrationConfig& cfg, PveStatus& next, const char*& problem) {
  char host[72];
  normalizeHost(cfg.serverHost, host, sizeof(host));
  char url[112];
  snprintf(url, sizeof(url), "https://%s/api2/json/cluster/resources", host);
  char auth[160];
  snprintf(auth, sizeof(auth), "PVEAPIToken=%s=%s", cfg.serverUser, cfg.serverSecret);

  JsonDocument filter;
  JsonObject fields = filter["data"][0].to<JsonObject>();
  for (const char* key : {"type", "status", "node", "cpu", "mem", "maxmem", "disk", "maxdisk",
                          "uptime", "storage", "template"}) {
    fields[key] = true;
  }
  JsonDocument doc;
  int code = httpGetJson(url, doc, auth, &filter);
  if (code != HTTP_CODE_OK) {
    problem = problemForCode(code);
    return false;
  }

  JsonArrayConst items = doc["data"];
  if (items.isNull()) {
    problem = "Bad reply";
    return false;
  }

  // The node: the one named in the settings, or the first one listed.
  for (JsonObjectConst item : items) {
    if (strcmp(item["type"] | "", "node") != 0) continue;
    const char* name = item["node"] | "";
    if (cfg.serverNode[0] ? strcmp(name, cfg.serverNode) != 0 : next.node[0] != 0) continue;
    strlcpy(next.node, name, sizeof(next.node));
    next.cpu = item["cpu"] | 0.0f;
    next.memUsed = item["mem"] | 0.0;
    next.memTotal = item["maxmem"] | 0.0;
    next.uptimeSec = item["uptime"] | 0u;
  }
  if (!next.node[0]) {
    problem = cfg.serverNode[0] ? "Node not found" : "No nodes";
    return false;
  }

  for (JsonObjectConst item : items) {
    const char* type = item["type"] | "";
    if (strcmp(type, "qemu") == 0 || strcmp(type, "lxc") == 0) {
      if ((item["template"] | 0) == 1) continue;
      next.guestsTotal++;
      if (strcmp(item["status"] | "", "running") == 0) next.guestsRunning++;
    } else if (strcmp(type, "storage") == 0 && strcmp(item["node"] | "", next.node) == 0) {
      // Disabled or unreachable storages report no size.
      double total = item["maxdisk"] | 0.0;
      if (total <= 0 || next.storageCount >= PVE_MAX_STORAGES) continue;
      PveStorage& st = next.storages[next.storageCount++];
      strlcpy(st.name, item["storage"] | "", sizeof(st.name));
      st.used = item["disk"] | 0.0;
      st.total = total;
    }
  }

  // Less often: the ZFS pool health.
  if (!lastZfsMs || millis() - lastZfsMs >= ZFS_INTERVAL_SEC * 1000UL) {
    lastZfsMs = millis();
    fetchZfs(host, auth, next.node);
  }
  copyZfs(next);
  return true;
}

}  // namespace

void pveHistorySnapshot(PveHistory& out) {
  lockData();
  out = history;
  unlockData();
}

bool takePveAlert(char* title, size_t titleSize, char* detail, size_t detailSize) {
  lockData();
  bool pending = alertPending;
  if (pending) {
    strlcpy(title, alertTitle_, titleSize);
    strlcpy(detail, alertDetail_, detailSize);
    alertPending = false;
  }
  unlockData();
  return pending;
}

PveStatus pveSnapshot() {
  lockData();
  PveStatus copy = status;
  unlockData();
  return copy;
}

void proxmoxRefreshNow() {
  refreshRequested = true;
}

void ensureProxmox() {
  const IntegrationConfig& cfg = fetchConfig();
  bool configured = cfg.serverHost[0] && (cfg.serverKind == SERVER_GLANCES || (cfg.serverUser[0] && cfg.serverSecret[0]));
  lockData();
  if (status.configured != configured || cfg.serverKind != activeKind) {
    activeKind = cfg.serverKind;
    status = PveStatus{};
    history = PveHistory{};
    zfs = ZfsState{};
    lastZfsMs = 0;
  }
  status.configured = configured;
  unlockData();
  if (!configured) return;
  if (!refreshRequested && millis() - lastPollMs < PROXMOX_INTERVAL_SEC * 1000UL) return;
  refreshRequested = false;
  lastPollMs = millis();

  PveStatus next = {};
  const char* problem = "Can't connect";
  bool ok = cfg.serverKind == SERVER_GLANCES ? glancesPoll(cfg, next, problem) : proxmoxPoll(cfg, next, problem);
  if (!ok) {
    storeProblem(problem);
    return;
  }
  next.configured = true;

  // Fullest first (a handful of items, so a simple insertion sort).
  for (int i = 1; i < next.storageCount; i++) {
    PveStorage st = next.storages[i];
    int j = i - 1;
    while (j >= 0 && next.storages[j].used / next.storages[j].total < st.used / st.total) {
      next.storages[j + 1] = next.storages[j];
      j--;
    }
    next.storages[j + 1] = st;
  }

  // The small widget's storage: the one chosen in the settings if it exists,
  // otherwise the fullest.
  if (next.storageCount > 0) {
    const PveStorage* pick = &next.storages[0];
    for (int i = 0; i < next.storageCount; i++) {
      if (cfg.serverStorage[0] && strcmp(next.storages[i].name, cfg.serverStorage) == 0) pick = &next.storages[i];
    }
    strlcpy(next.storage, pick->name, sizeof(next.storage));
    next.storageUsed = pick->used;
    next.storageTotal = pick->total;
  }

  next.ok = true;
  next.hasData = true;
  lockData();
  if (!status.ok && status.hasData) logEvent(EV_OK, "%s back online", serverServiceName(activeKind));
  status = next;
  unlockData();
  dataDirty = true;

  appendHistory(percentByte(next.cpu * 100.0),
                percentByte(next.memTotal > 0 ? next.memUsed / next.memTotal * 100.0 : NAN));
}
