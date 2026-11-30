// Scrutiny disk health and SABnzbd downloads.
//   Scrutiny: GET /api/summary (no login)
//   SABnzbd:  GET /api?mode=queue&output=json&apikey=KEY
#include "app.h"

namespace {

DiskStatus disks = {};          // guarded by dataMutex
DownloadsStatus downloads = {};  // guarded by dataMutex
volatile bool refreshRequested = true;
unsigned long lastScrutinyMs = 0;
unsigned long lastDownloadsMs = 0;

bool diskAlertPending = false;  // guarded by dataMutex
char diskAlertTitle[24];
char diskAlertDetail[48];
char failingBefore[40] = "";  // fetch task only: names failing at the last check
bool firstDiskCheck = true;

// "http://host:port/path" or "host:port" -> "http://host:port"
void baseUrl(const char* in, char* out, size_t size) {
  const char* scheme = "http://";
  if (strncmp(in, "https://", 8) == 0) {
    scheme = "https://";
    in += 8;
  } else if (strncmp(in, "http://", 7) == 0) {
    in += 7;
  }
  snprintf(out, size, "%s%.*s", scheme, (int)strcspn(in, "/"), in);
}

String urlEncode(const char* s) {
  String out;
  for (; *s; s++) {
    char c = *s;
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += c;
    } else {
      char hex[4];
      snprintf(hex, sizeof(hex), "%%%02X", (unsigned char)c);
      out += hex;
    }
  }
  return out;
}

const char* problemForCode(int code) {
  if (code == 401 || code == 403) return "Login refused";
  if (code == 404) return "Not found";
  if (code == HTTP_JSON_BAD_REPLY) return "Bad reply";
  if (code < 0) return "Offline";
  return "Server error";
}

// =========================================================
// SCRUTINY
// =========================================================
void fetchScrutiny(const char* host) {
  char base[80], url[112];
  baseUrl(host, base, sizeof(base));
  snprintf(url, sizeof(url), "%s/api/summary", base);

  // The summary is large (it includes temperature history); keep only these.
  JsonDocument filter;
  JsonObject drive = filter["data"]["summary"]["*"].to<JsonObject>();
  drive["device"]["device_name"] = true;
  drive["device"]["device_status"] = true;
  drive["device"]["archived"] = true;
  drive["smart"]["temp"] = true;
  JsonDocument doc;
  int code = httpGetJson(url, doc, nullptr, &filter);

  DiskStatus next = {};
  next.configured = true;
  next.hottestC = -1;
  if (code != HTTP_CODE_OK || doc["data"]["summary"].isNull()) {
    next = diskSnapshot();
    next.ok = false;
    strlcpy(next.problem, code == HTTP_CODE_OK ? "Bad reply" : problemForCode(code), sizeof(next.problem));
    lockData();
    disks = next;
    unlockData();
    return;
  }

  for (JsonPairConst pair : doc["data"]["summary"].as<JsonObjectConst>()) {
    JsonObjectConst device = pair.value()["device"];
    if (device["archived"] | false) continue;
    const char* name = device["device_name"] | "?";
    next.count++;
    if ((device["device_status"] | 0) != 0) {
      next.failing++;
      if (next.failingNames[0]) strlcat(next.failingNames, ", ", sizeof(next.failingNames));
      strlcat(next.failingNames, name, sizeof(next.failingNames));
    }
    int temp = pair.value()["smart"]["temp"] | -1;
    if (temp > next.hottestC) {
      next.hottestC = temp;
      strlcpy(next.hottestName, name, sizeof(next.hottestName));
    }
  }
  next.ok = next.hasData = true;

  // A pop-up when a drive starts failing (or is failing when Deskbuddy starts).
  if (next.failing > 0 && (firstDiskCheck || strcmp(next.failingNames, failingBefore) != 0)) {
    bool newDrive = firstDiskCheck;
    // Only names that weren't failing before count as news.
    char names[40];
    strlcpy(names, next.failingNames, sizeof(names));
    for (char* tok = strtok(names, ", "); tok && !newDrive; tok = strtok(nullptr, ", ")) {
      if (!strstr(failingBefore, tok)) newDrive = true;
    }
    if (newDrive) {
      lockData();
      strlcpy(diskAlertTitle, next.failing == 1 ? "Disk failing" : "Disks failing", sizeof(diskAlertTitle));
      snprintf(diskAlertDetail, sizeof(diskAlertDetail), "%s (Scrutiny)", next.failingNames);
      diskAlertPending = true;
      unlockData();
    }
  }
  strlcpy(failingBefore, next.failingNames, sizeof(failingBefore));
  firstDiskCheck = false;

  lockData();
  disks = next;
  unlockData();
  dataDirty = true;
}

// =========================================================
// SABNZBD
// =========================================================
// "0:12:34" (h:mm:ss), or "1:02:03:04" with days in front -> seconds.
long parseTimeLeft(const char* text) {
  long parts[4] = {0, 0, 0, 0};
  int n = 0;
  for (const char* p = text; *p && n < 4;) {
    char* end;
    parts[n++] = strtol(p, &end, 10);
    if (*end != ':') break;
    p = end + 1;
  }
  const long unit[4] = {1, 60, 3600, 86400};  // from the right: s, m, h, d
  long total = 0;
  for (int i = 0; i < n; i++) total += parts[n - 1 - i] * unit[i];
  return total;
}

void fetchSab(const IntegrationConfig& cfg, DownloadsStatus& out) {
  char base[80], url[200];
  baseUrl(cfg.sabHost, base, sizeof(base));
  snprintf(url, sizeof(url), "%s/api?mode=queue&output=json&limit=1&apikey=%s", base, urlEncode(cfg.sabKey).c_str());
  JsonDocument filter;
  filter["queue"]["kbpersec"] = true;
  filter["queue"]["noofslots_total"] = true;
  filter["queue"]["timeleft"] = true;
  filter["queue"]["paused"] = true;
  filter["error"] = true;
  JsonDocument doc;
  int code = httpGetJson(url, doc, nullptr, &filter);
  out.configured = true;
  if (code != HTTP_CODE_OK) {
    out.ok = false;
    strlcpy(out.problem, problemForCode(code), sizeof(out.problem));
    return;
  }
  JsonObjectConst q = doc["queue"];
  if (q.isNull()) {  // e.g. {"status":false,"error":"API Key Incorrect"}
    out.ok = false;
    strlcpy(out.problem, doc["error"].is<const char*>() ? "API key refused" : "Bad reply", sizeof(out.problem));
    return;
  }
  out.downBps = atof(q["kbpersec"] | "0") * 1024.0;
  out.queued = q["noofslots_total"] | 0;
  out.secondsLeft = out.queued > 0 ? parseTimeLeft(q["timeleft"] | "") : -1;
  out.paused = q["paused"] | false;
  out.ok = out.hasData = true;
  out.problem[0] = 0;
}

}  // namespace

DiskStatus diskSnapshot() {
  lockData();
  DiskStatus copy = disks;
  unlockData();
  return copy;
}

DownloadsStatus downloadsSnapshot() {
  lockData();
  DownloadsStatus copy = downloads;
  unlockData();
  return copy;
}

bool takeDiskAlert(char* title, size_t titleSize, char* detail, size_t detailSize) {
  lockData();
  bool pending = diskAlertPending;
  if (pending) {
    strlcpy(title, diskAlertTitle, titleSize);
    strlcpy(detail, diskAlertDetail, detailSize);
    diskAlertPending = false;
  }
  unlockData();
  return pending;
}

void homelabRefreshNow() {
  refreshRequested = true;
}

void ensureScrutiny() {
  IntegrationConfig cfg = integrationsSnapshot();
  bool configured = cfg.scrutinyHost[0] != 0;
  lockData();
  if (disks.configured != configured) disks = DiskStatus{};
  disks.configured = configured;
  unlockData();
  if (!configured) return;
  if (!refreshRequested && lastScrutinyMs && millis() - lastScrutinyMs < SCRUTINY_INTERVAL_SEC * 1000UL) return;
  lastScrutinyMs = millis();
  fetchScrutiny(cfg.scrutinyHost);
}

void ensureDownloads() {
  IntegrationConfig cfg = integrationsSnapshot();
  bool configured = cfg.sabHost[0] && cfg.sabKey[0];
  bool force = refreshRequested;
  refreshRequested = false;  // ensureScrutiny runs first and has seen it
  if (!configured) {
    lockData();
    downloads = DownloadsStatus{};
    unlockData();
    return;
  }
  if (!force && lastDownloadsMs && millis() - lastDownloadsMs < DOWNLOADS_INTERVAL_SEC * 1000UL) return;
  lastDownloadsMs = millis();

  DownloadsStatus next = downloadsSnapshot();
  fetchSab(cfg, next);
  lockData();
  downloads = next;
  unlockData();
  dataDirty = true;
}
