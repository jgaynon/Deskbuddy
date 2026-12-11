// Ad blocker status, from AdGuard Home (adguardPoll) or Pi-hole. Pi-hole v6 has a
// REST API (v5's api.php is not supported):
//   GET /api/stats/summary  queries, blocked, clients, block list size
//   GET /api/dns/blocking   whether blocking is on
//   GET /api/history        10-minute buckets for the last 24 hours
// Without a Pi-hole password these work as they are. With one, Ghostlight logs
// in (POST /api/auth) with the password, ideally an app password, and sends the
// session ID it gets back. Runs in the fetch task.
#include "app.h"

namespace {

PiholeStatus status = {};  // guarded by dataMutex
volatile bool refreshRequested = true;
unsigned long lastPollMs = 0;
unsigned long lastHistoryMs = 0;  // 0 = with the next poll
char sid[64] = "";               // current session, "" = none

void storeProblem(const char* text) {
  lockData();
  status.ok = false;
  strlcpy(status.problem, text, sizeof(status.problem));
  unlockData();
}

// Logs in with the password. Returns true when a session ID was stored.
bool login(const char* base, const char* password) {
  char url[120];
  snprintf(url, sizeof(url), "%s/api/auth", base);
  bool https = strncmp(url, "https://", 8) == 0;
  WiFiClientSecure secureClient;
  WiFiClient plainClient;
  if (https) secureClient.setInsecure();
  HTTPClient http;
  http.setTimeout(8000);
  http.setConnectTimeout(5000);
  if (!(https ? http.begin(secureClient, url) : http.begin(plainClient, url))) return false;
  http.addHeader("Content-Type", "application/json");
  JsonDocument body;
  body["password"] = password;
  String text;
  serializeJson(body, text);
  int code = http.POST(text);
  bool ok = false;
  if (code == HTTP_CODE_OK) {
    JsonDocument reply;
    if (!deserializeJson(reply, http.getString())) {
      const char* s = reply["session"]["sid"] | "";
      if (reply["session"]["valid"] | false) {
        strlcpy(sid, s, sizeof(sid));  // empty when Pi-hole has no password
        ok = true;
      }
    }
  }
  http.end();
  return ok;
}

// GET with the session ID; logs in again once if Pi-hole refuses it.
int apiGet(const char* base, const char* path, const char* password, JsonDocument& doc, const JsonDocument* filter) {
  char url[140];
  snprintf(url, sizeof(url), "%s%s", base, path);
  int code = httpGetJson(url, doc, sid[0] ? sid : nullptr, filter, "X-FTL-SID");
  if (code == 401 && password[0] && login(base, password)) {
    doc.clear();
    code = httpGetJson(url, doc, sid[0] ? sid : nullptr, filter, "X-FTL-SID");
  }
  return code;
}

const char* problemForCode(int code, bool hasPassword) {
  if (code == 401) return hasPassword ? "Password refused" : "Password needed";
  if (code == 404) return "Not Pi-hole v6";
  if (code == HTTP_JSON_BAD_REPLY) return "Bad reply";
  if (code < 0) return "Pi-hole offline";
  return "Pi-hole error";
}

// Saves the history. Very busy networks are scaled down to fit in 16 bits: the
// graph only shows the share that was blocked.
void storeHistory(PiholeStatus& next, const uint32_t* total, const uint32_t* blocked, int count) {
  uint32_t most = 0;
  for (int i = 0; i < count; i++) most = max(most, total[i]);
  uint32_t divide = most / 65536 + 1;
  next.historyCount = count;
  for (int i = 0; i < count; i++) {
    next.historyTotal[i] = total[i] / divide;
    next.historyBlocked[i] = min(blocked[i], total[i]) / divide;
  }
}

// Adds the 10-minute buckets up into hours, newest last.
void fetchHistory(const char* base, const char* password, PiholeStatus& next) {
  JsonDocument filter;
  filter["history"][0]["total"] = true;
  filter["history"][0]["blocked"] = true;
  JsonDocument doc;
  if (apiGet(base, "/api/history", password, doc, &filter) != HTTP_CODE_OK) return;
  JsonArrayConst buckets = doc["history"];
  int n = buckets.size();
  if (n == 0) return;
  uint32_t total[PIHOLE_HISTORY] = {}, blocked[PIHOLE_HISTORY] = {};
  int hours = min(PIHOLE_HISTORY, (n + 5) / 6);
  for (int i = 0; i < n; i++) {
    int fromEnd = (n - 1 - i) / 6;  // 0 = the latest hour
    if (fromEnd >= hours) continue;
    int slot = hours - 1 - fromEnd;
    total[slot] += buckets[i]["total"] | 0u;
    blocked[slot] += buckets[i]["blocked"] | 0u;
  }
  storeHistory(next, total, blocked, hours);
}

bool piholePoll(const IntegrationConfig& cfg, const char* base, PiholeStatus& next, const char*& problem) {
  bool hasPassword = cfg.blockerPassword[0] != 0;
  if (hasPassword && !sid[0] && !login(base, cfg.blockerPassword)) {
    problem = "Password refused";
    return false;
  }

  JsonDocument filter;
  filter["queries"]["total"] = true;
  filter["queries"]["blocked"] = true;
  filter["queries"]["percent_blocked"] = true;
  filter["clients"]["active"] = true;
  filter["gravity"]["domains_being_blocked"] = true;
  JsonDocument doc;
  int code = apiGet(base, "/api/stats/summary", cfg.blockerPassword, doc, &filter);
  if (code != HTTP_CODE_OK) {
    problem = problemForCode(code, hasPassword);
    return false;
  }

  next.total = doc["queries"]["total"] | 0u;
  next.blocked = doc["queries"]["blocked"] | 0u;
  next.percent = doc["queries"]["percent_blocked"] | 0.0f;
  next.clients = doc["clients"]["active"] | 0;
  next.listed = doc["gravity"]["domains_being_blocked"] | 0u;

  JsonDocument blocking;
  if (apiGet(base, "/api/dns/blocking", cfg.blockerPassword, blocking, nullptr) == HTTP_CODE_OK) {
    next.blocking = strcmp(blocking["blocking"] | "enabled", "disabled") != 0;
  } else {
    next.blocking = true;
  }

  if (!lastHistoryMs || millis() - lastHistoryMs >= PIHOLE_HISTORY_INTERVAL_SEC * 1000UL) {
    lastHistoryMs = millis();
    fetchHistory(base, cfg.blockerPassword, next);
  }
  return true;
}

// AdGuard Home, with HTTP basic auth.
//   GET /control/status  whether protection is on
//   GET /control/stats   queries and blocked: totals, and per hour (per day when
//                        AdGuard is set to keep more than a day)
bool adguardPoll(const IntegrationConfig& cfg, const char* base, PiholeStatus& next, const char*& problem) {
  auto get = [&](const char* path, JsonDocument& doc, const JsonDocument& filter) {
    String url = String(base) + path;
    HttpJsonRequest request;
    request.url = url.c_str();
    request.filter = &filter;
    request.user = cfg.blockerUser;
    request.password = cfg.blockerPassword;
    return httpJson(request, doc);
  };
  JsonDocument filter, stats;
  for (const char* key : {"num_dns_queries", "num_blocked_filtering", "dns_queries", "blocked_filtering"}) {
    filter[key] = true;
  }
  int code = get("/control/stats", stats, filter);
  if (code != HTTP_CODE_OK || !stats["num_dns_queries"].is<uint32_t>()) {
    problem = code == 401 || code == 403 ? (cfg.blockerPassword[0] ? "Login refused" : "Login needed")
            : code == 404                ? "Not AdGuard Home"
            : code < 0 && code != HTTP_JSON_BAD_REPLY ? "AdGuard offline" : "Bad reply";
    return false;
  }
  next.total = stats["num_dns_queries"];
  next.blocked = stats["num_blocked_filtering"] | 0u;
  next.percent = next.total ? 100.0f * next.blocked / next.total : 0;

  uint32_t total[PIHOLE_HISTORY] = {}, blocked[PIHOLE_HISTORY] = {};
  JsonArrayConst all = stats["dns_queries"], stopped = stats["blocked_filtering"];
  int count = min((int)all.size(), PIHOLE_HISTORY);  // oldest first
  for (int i = 0; i < count; i++) {
    int at = all.size() - count + i;
    total[i] = all[at] | 0u;
    blocked[i] = stopped[at] | 0u;
  }
  storeHistory(next, total, blocked, count);

  JsonDocument statusFilter, reply;
  statusFilter["protection_enabled"] = true;
  next.blocking = get("/control/status", reply, statusFilter) != HTTP_CODE_OK || (reply["protection_enabled"] | true);
  return true;
}

}  // namespace

PiholeStatus piholeSnapshot() {
  lockData();
  PiholeStatus copy = status;
  unlockData();
  return copy;
}

void piholeRefreshNow() {
  refreshRequested = true;
}

void ensurePihole() {
  const IntegrationConfig& cfg = fetchConfig();
  bool configured = cfg.blockerHost[0] != 0;
  static uint8_t activeKind = BLOCKER_PIHOLE;
  lockData();
  if (status.configured != configured || cfg.blockerKind != activeKind) {
    activeKind = cfg.blockerKind;
    status = PiholeStatus{};
    sid[0] = 0;
    lastHistoryMs = 0;
  }
  status.configured = configured;
  unlockData();
  if (!configured) return;
  if (!refreshRequested && millis() - lastPollMs < PIHOLE_INTERVAL_SEC * 1000UL) return;
  if (refreshRequested) {
    sid[0] = 0;  // the settings may have changed: log in afresh
    lastHistoryMs = 0;
  }
  refreshRequested = false;
  lastPollMs = millis();

  char base[80];
  httpBaseUrl(cfg.blockerHost, base, sizeof(base));
  PiholeStatus next = piholeSnapshot();  // keeps the history between its fetches
  next.configured = true;
  const char* problem = "Can't connect";
  bool ok = cfg.blockerKind == BLOCKER_ADGUARD ? adguardPoll(cfg, base, next, problem) : piholePoll(cfg, base, next, problem);
  if (!ok) {
    storeProblem(problem);
    return;
  }

  next.ok = next.hasData = true;
  next.problem[0] = 0;
  lockData();
  status = next;
  unlockData();
  dataDirty = true;
}
