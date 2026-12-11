// qBittorrent and Transmission for the downloads widget. homelab.cpp decides when
// to ask, and does SABnzbd. Runs in the fetch task.
//
// Only torrents that are downloading or waiting to count as the queue: paused and
// finished ones tend to stay in the list for good.
#include "app.h"

namespace {

// The login: qBittorrent's cookie or Transmission's session ID. Forgotten when
// the settings change.
char session[128] = "";

// Adds up the torrents. The one that is downloading fastest gives the bar.
struct QueueTotals {
  double bytesLeft = 0;
  double fastest = -1;
  int percent = -1;
  int count = 0;

  void add(double left, double speed, double done) {
    count++;
    bytesLeft += left;
    if (speed > fastest) {
      fastest = speed;
      percent = constrain((int)(done * 100.0 + 0.05), 0, 100);
    }
  }
  void store(DownloadsStatus& out) const {
    out.queued = count;
    out.mbLeft = bytesLeft / (1024.0 * 1024.0);
    out.secondsLeft = count && out.downBps >= 1024 ? (long)(bytesLeft / out.downBps) : -1;
    out.jobPercent = count ? percent : -1;
  }
};

// Torrents that stopped with an error: the ones not there at the last check are news.
constexpr int MAX_FAILED = 12;
uint32_t failedBefore[MAX_FAILED];
int failedBeforeCount = -1;  // -1 = not checked yet

// =========================================================
// QBITTORRENT
// =========================================================
// Logging in gives a cookie. Not needed when qBittorrent is set to skip the
// login for this network.
bool qbLogin(const IntegrationConfig& cfg, const char* base) {
  String url = String(base) + "/api/v2/auth/login";
  String body = "username=" + urlEncode(cfg.downloadsUser) + "&password=" + urlEncode(cfg.downloadsSecret);
  HttpJsonRequest request;
  request.url = url.c_str();
  request.body = body.c_str();
  request.bodyType = "application/x-www-form-urlencoded";
  request.headerName[0] = "Referer";  // it must match the address
  request.headerValue[0] = base;
  request.replyHeader = "Set-Cookie";
  request.replyValue = session;
  request.replyValueSize = sizeof(session);
  session[0] = 0;
  JsonDocument ignored;  // the reply is just "Ok."
  httpJson(request, ignored);
  session[strcspn(session, ";")] = 0;  // "SID=abc; HttpOnly; path=/" -> "SID=abc"
  return session[0] != 0;
}

int qbGet(const IntegrationConfig& cfg, const char* path, JsonDocument& doc, const JsonDocument& filter) {
  char base[80];
  httpBaseUrl(cfg.downloadsHost, base, sizeof(base));
  String url = String(base) + path;
  HttpJsonRequest request;
  request.url = url.c_str();
  request.filter = &filter;
  request.headerName[0] = "Cookie";
  request.headerValue[0] = session;
  int code = httpJson(request, doc);
  if ((code == 401 || code == 403) && cfg.downloadsSecret[0] && qbLogin(cfg, base)) {
    doc.clear();
    code = httpJson(request, doc);
  }
  return code;
}

int qbPoll(const IntegrationConfig& cfg, DownloadsStatus& out) {
  JsonDocument filter, info;
  filter["dl_info_speed"] = true;
  int code = qbGet(cfg, "/api/v2/transfer/info", info, filter);
  if (code != HTTP_CODE_OK) return code;
  if (!info["dl_info_speed"].is<double>()) return HTTP_JSON_BAD_REPLY;

  JsonDocument listFilter, list;
  for (const char* key : {"amount_left", "dlspeed", "progress", "state"}) listFilter[0][key] = true;
  code = qbGet(cfg, "/api/v2/torrents/info?filter=downloading", list, listFilter);
  if (code != HTTP_CODE_OK) return code;
  out.downBps = info["dl_info_speed"].as<double>();
  QueueTotals totals;
  for (JsonObjectConst t : list.as<JsonArrayConst>()) {
    const char* state = t["state"] | "";
    if (strcmp(state, "pausedDL") == 0 || strcmp(state, "stoppedDL") == 0) continue;
    totals.add(t["amount_left"] | 0.0, t["dlspeed"] | 0.0, t["progress"] | 0.0);
  }
  totals.store(out);
  return HTTP_CODE_OK;
}

// =========================================================
// TRANSMISSION
// =========================================================
// Every request is a POST. The first one is refused with 409 and the session ID
// to use from then on.
int transmissionRpc(const IntegrationConfig& cfg, const char* body, JsonDocument& doc, const JsonDocument& filter) {
  char base[80];
  httpBaseUrl(cfg.downloadsHost, base, sizeof(base));
  String url = String(base) + "/transmission/rpc";
  char fresh[sizeof(session)] = "";
  HttpJsonRequest request;
  request.url = url.c_str();
  request.body = body;
  request.filter = &filter;
  request.user = cfg.downloadsUser;
  request.password = cfg.downloadsSecret;
  request.headerName[0] = "X-Transmission-Session-Id";
  request.headerValue[0] = session;
  request.replyHeader = "X-Transmission-Session-Id";
  request.replyValue = fresh;
  request.replyValueSize = sizeof(fresh);
  int code = httpJson(request, doc);
  if (code == 409 && fresh[0]) {
    strlcpy(session, fresh, sizeof(session));
    doc.clear();
    code = httpJson(request, doc);
  }
  return code;
}

int transmissionPoll(const IntegrationConfig& cfg, DownloadsStatus& out) {
  JsonDocument filter, list;
  JsonObject f = filter["arguments"]["torrents"][0].to<JsonObject>();
  for (const char* key : {"status", "percentDone", "leftUntilDone", "rateDownload"}) f[key] = true;
  int code = transmissionRpc(cfg,
                             "{\"method\":\"torrent-get\",\"arguments\":{\"fields\":"
                             "[\"status\",\"percentDone\",\"leftUntilDone\",\"rateDownload\"]}}",
                             list, filter);
  if (code != HTTP_CODE_OK) return code;
  JsonArrayConst torrents = list["arguments"]["torrents"];
  if (torrents.isNull()) return HTTP_JSON_BAD_REPLY;
  QueueTotals totals;
  out.downBps = 0;
  for (JsonObjectConst t : torrents) {
    int status = t["status"] | 0;
    if (status != 3 && status != 4) continue;  // waiting to download, downloading
    double speed = t["rateDownload"] | 0.0;
    out.downBps += speed;
    totals.add(t["leftUntilDone"] | 0.0, speed, t["percentDone"] | 0.0);
  }
  totals.store(out);
  return HTTP_CODE_OK;
}

}  // namespace

void torrentsForget() {
  session[0] = 0;
  failedBeforeCount = -1;
}

int torrentsPoll(const IntegrationConfig& cfg, DownloadsStatus& out) {
  out.paused = false;
  return cfg.downloadsKind == DOWNLOADS_QBITTORRENT ? qbPoll(cfg, out) : transmissionPoll(cfg, out);
}

// Free space where the downloads go. qBittorrent only gives it together with the
// whole torrent list, so it's left out there.
float torrentsFreeGb(const IntegrationConfig& cfg) {
  if (cfg.downloadsKind != DOWNLOADS_TRANSMISSION) return -1;
  JsonDocument filter, reply;
  filter["arguments"]["download-dir"] = true;
  if (transmissionRpc(cfg, "{\"method\":\"session-get\",\"arguments\":{\"fields\":[\"download-dir\"]}}", reply, filter) !=
      HTTP_CODE_OK) {
    return -1;
  }
  JsonDocument ask;
  ask["method"] = "free-space";
  ask["arguments"]["path"] = reply["arguments"]["download-dir"];
  String body;
  serializeJson(ask, body);
  JsonDocument sizeFilter, size;
  sizeFilter["arguments"]["size-bytes"] = true;
  if (transmissionRpc(cfg, body.c_str(), size, sizeFilter) != HTTP_CODE_OK) return -1;
  double bytes = size["arguments"]["size-bytes"] | -1.0;
  return bytes < 0 ? -1.0f : (float)(bytes / (1024.0 * 1024.0 * 1024.0));
}

// How many torrents have failed since the last call, and the name of one of them.
// The first call only takes note of what had failed already.
int torrentsNewFailures(const IntegrationConfig& cfg, char* name, size_t nameSize) {
  bool qb = cfg.downloadsKind == DOWNLOADS_QBITTORRENT;
  JsonDocument filter, list;
  int code;
  if (qb) {
    filter[0]["name"] = true;
    filter[0]["hash"] = true;
    code = qbGet(cfg, "/api/v2/torrents/info?filter=errored", list, filter);
  } else {
    JsonObject f = filter["arguments"]["torrents"][0].to<JsonObject>();
    for (const char* key : {"name", "hashString", "error"}) f[key] = true;
    code = transmissionRpc(cfg, "{\"method\":\"torrent-get\",\"arguments\":{\"fields\":[\"name\",\"hashString\",\"error\"]}}",
                           list, filter);
  }
  if (code != HTTP_CODE_OK) return 0;

  JsonArrayConst torrents = qb ? list.as<JsonArrayConst>() : list["arguments"]["torrents"].as<JsonArrayConst>();
  uint32_t failedNow[MAX_FAILED];
  int count = 0, fresh = 0;
  for (JsonObjectConst t : torrents) {
    // 3 is an error on this machine, such as a full disk. Trackers that don't
    // answer (1 and 2) come and go by themselves.
    if (!qb && (t["error"] | 0) != 3) continue;
    if (count >= MAX_FAILED) break;
    const char* hash = t[qb ? "hash" : "hashString"] | "";
    uint32_t id = textHash(String(hash));
    failedNow[count++] = id;
    bool known = failedBeforeCount < 0;
    for (int i = 0; i < failedBeforeCount && !known; i++) known = failedBefore[i] == id;
    if (known) continue;
    if (!fresh) strlcpy(name, t["name"] | "", nameSize);
    fresh++;
  }
  memcpy(failedBefore, failedNow, sizeof(uint32_t) * count);
  failedBeforeCount = count;
  return fresh;
}
