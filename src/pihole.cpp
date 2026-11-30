// Pi-hole v6 status from its REST API (Pi-hole v5's api.php is not supported).
//   GET /api/stats/summary  queries, blocked, clients, block list size
//   GET /api/dns/blocking   whether blocking is on
//   GET /api/history        10-minute buckets for the last 24 hours
// Without a Pi-hole password these work as they are. With one, Deskbuddy logs
// in (POST /api/auth) with the password, ideally an app password, and sends the
// session ID it gets back. Runs in the fetch task.
#include "app.h"

namespace {

PiholeStatus status = {};  // guarded by dataMutex
volatile bool refreshRequested = true;
unsigned long lastPollMs = 0;
unsigned long lastHistoryMs = 0;  // 0 = with the next poll
char sid[64] = "";               // current session, "" = none

// "http://pi.hole/admin/" -> "http://pi.hole"; plain addresses get http://.
void baseUrl(const char* in, char* out, size_t size) {
  const char* scheme = "http://";
  if (strncmp(in, "https://", 8) == 0) {
    scheme = "https://";
    in += 8;
  } else if (strncmp(in, "http://", 7) == 0) {
    in += 7;
  }
  size_t hostLen = strcspn(in, "/");
  snprintf(out, size, "%s%.*s", scheme, (int)hostLen, in);
}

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
  next.historyCount = hours;
  for (int i = 0; i < hours; i++) {
    next.historyTotal[i] = (uint16_t)min(total[i], (uint32_t)65535);
    next.historyBlocked[i] = (uint16_t)min(blocked[i], (uint32_t)65535);
  }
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
  IntegrationConfig cfg = integrationsSnapshot();
  bool configured = cfg.piholeHost[0] != 0;
  lockData();
  if (status.configured != configured) {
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
  baseUrl(cfg.piholeHost, base, sizeof(base));
  bool hasPassword = cfg.piholePassword[0] != 0;
  if (hasPassword && !sid[0] && !login(base, cfg.piholePassword)) {
    storeProblem("Password refused");
    return;
  }

  JsonDocument filter;
  filter["queries"]["total"] = true;
  filter["queries"]["blocked"] = true;
  filter["queries"]["percent_blocked"] = true;
  filter["clients"]["active"] = true;
  filter["gravity"]["domains_being_blocked"] = true;
  JsonDocument doc;
  int code = apiGet(base, "/api/stats/summary", cfg.piholePassword, doc, &filter);
  if (code != HTTP_CODE_OK) {
    storeProblem(problemForCode(code, hasPassword));
    return;
  }

  PiholeStatus next = piholeSnapshot();  // keeps the history between its fetches
  next.configured = true;
  next.total = doc["queries"]["total"] | 0u;
  next.blocked = doc["queries"]["blocked"] | 0u;
  next.percent = doc["queries"]["percent_blocked"] | 0.0f;
  next.clients = doc["clients"]["active"] | 0;
  next.listed = doc["gravity"]["domains_being_blocked"] | 0u;

  JsonDocument blocking;
  if (apiGet(base, "/api/dns/blocking", cfg.piholePassword, blocking, nullptr) == HTTP_CODE_OK) {
    next.blocking = strcmp(blocking["blocking"] | "enabled", "disabled") != 0;
  } else {
    next.blocking = true;
  }

  if (!lastHistoryMs || millis() - lastHistoryMs >= PIHOLE_HISTORY_INTERVAL_SEC * 1000UL) {
    lastHistoryMs = millis();
    fetchHistory(base, cfg.piholePassword, next);
  }

  next.ok = next.hasData = true;
  next.problem[0] = 0;
  lockData();
  status = next;
  unlockData();
  dataDirty = true;
}
