// Glances (nicolargo.github.io/glances), for any Linux, macOS or Windows server:
// run "glances -w" on it. Fills in the same status as Proxmox (proxmox.cpp
// decides when to ask). Runs in the fetch task.
//   GET /api/4/quicklook   CPU and memory, in percent
//   GET /api/4/fs          file systems
//   GET /api/4/uptime      e.g. "12 days, 4:32:10"
//   GET /api/4/system      the host name
//   GET /api/4/containers  Docker and Podman
// Glances 3 has the same under /api/3 ("docker" instead of "containers").
#include "app.h"

namespace {

int apiVersion = 4;

int glancesGet(const IntegrationConfig& cfg, const char* what, JsonDocument& doc, const JsonDocument* filter = nullptr) {
  char base[80], url[112];
  httpBaseUrl(cfg.serverHost, base, sizeof(base));
  snprintf(url, sizeof(url), "%s/api/%d/%s", base, apiVersion, what);
  HttpJsonRequest request;
  request.url = url;
  request.filter = filter;
  request.user = cfg.serverUser[0] ? cfg.serverUser : "glances";  // its default user name
  request.password = cfg.serverSecret;
  return httpJson(request, doc);
}

// "12 days, 4:32:10" or "4:32:10" -> seconds
uint32_t uptimeSeconds(const char* text) {
  uint32_t days = 0;
  if (const char* day = strstr(text, " day")) {
    days = strtoul(text, nullptr, 10);
    const char* comma = strchr(day, ',');
    text = comma ? comma + 1 : "";
  }
  unsigned h = 0, m = 0, s = 0;
  sscanf(text, " %u:%u:%u", &h, &m, &s);
  return days * 86400 + h * 3600 + m * 60 + s;
}

// "/" stays "/", "/mnt/media" -> "media", "C:\" -> "C:"
void storageName(const char* mount, char* out, size_t size) {
  auto isSlash = [](char c) { return c == '/' || c == '\\'; };
  size_t end = strlen(mount);
  while (end > 1 && isSlash(mount[end - 1])) end--;
  size_t start = end;
  while (start > 0 && !isSlash(mount[start - 1])) start--;
  if (start == end) start = 0;
  strlcpy(out, mount + start, min(size, end - start + 1));
}

}  // namespace

bool glancesPoll(const IntegrationConfig& cfg, PveStatus& out, const char*& problem) {
  JsonDocument quickFilter;
  quickFilter["cpu"] = true;
  quickFilter["mem"] = true;
  JsonDocument quick;
  int code = glancesGet(cfg, "quicklook", quick, &quickFilter);
  if (code == 404) {
    apiVersion = apiVersion == 4 ? 3 : 4;
    code = glancesGet(cfg, "quicklook", quick, &quickFilter);
  }
  if (code != HTTP_CODE_OK || !quick["cpu"].is<float>()) {
    problem = code == 401 || code == 403 ? "Login refused"
            : code == 404                ? "Not Glances"
            : code < 0 && code != HTTP_JSON_BAD_REPLY ? "Server offline" : "Bad reply";
    return false;
  }
  out.cpu = quick["cpu"].as<float>() / 100.0f;
  out.memUsed = quick["mem"] | 0.0;  // only the percentage is shown
  out.memTotal = 100.0;

  // The rest is optional: each can be switched off in Glances.
  {
    JsonDocument filter, system, uptime;
    filter["hostname"] = true;
    if (glancesGet(cfg, "system", system, &filter) == HTTP_CODE_OK) {
      strlcpy(out.node, system["hostname"] | "", sizeof(out.node));
    }
    if (!out.node[0]) strlcpy(out.node, "Server", sizeof(out.node));
    if (glancesGet(cfg, "uptime", uptime) == HTTP_CODE_OK) {
      out.uptimeSec = uptimeSeconds(uptime.as<JsonVariantConst>() | "");
    }
  }
  {
    JsonDocument filter, fs;
    for (const char* key : {"device_name", "mnt_point", "size", "used"}) filter[0][key] = true;
    if (glancesGet(cfg, "fs", fs, &filter) == HTTP_CODE_OK) {
      JsonArrayConst items = fs.as<JsonArrayConst>();
      for (size_t i = 0; i < items.size() && out.storageCount < PVE_MAX_STORAGES; i++) {
        double total = items[i]["size"] | 0.0;
        const char* device = items[i]["device_name"] | "";
        const char* mount = items[i]["mnt_point"] | "";
        if (total <= 0) continue;
        // The same disk mounted in several places (common when Glances runs in
        // Docker) counts once, under its shortest path.
        bool duplicate = false;
        for (size_t j = 0; j < items.size() && !duplicate; j++) {
          if (j == i || strcmp(items[j]["device_name"] | "", device) != 0 || (items[j]["size"] | 0.0) != total) continue;
          size_t other = strlen(items[j]["mnt_point"] | ""), mine = strlen(mount);
          duplicate = other < mine || (other == mine && j < i);
        }
        if (duplicate) continue;
        PveStorage& st = out.storages[out.storageCount++];
        storageName(mount, st.name, sizeof(st.name));
        st.used = items[i]["used"] | 0.0;
        st.total = total;
      }
    }
  }

  // Glances 4 answers with a list. Glances 3 has the list inside "containers".
  JsonDocument filter, reply;
  bool v4 = apiVersion == 4;
  JsonObject fields = v4 ? filter[0].to<JsonObject>() : filter["containers"][0].to<JsonObject>();
  fields["status"] = true;
  fields["Status"] = true;
  if (glancesGet(cfg, v4 ? "containers" : "docker", reply, &filter) == HTTP_CODE_OK) {
    JsonArrayConst list = v4 ? reply.as<JsonArrayConst>() : reply["containers"].as<JsonArrayConst>();
    for (JsonObjectConst c : list) {
      const char* state = c["status"] | (c["Status"] | "");
      out.guestsTotal++;
      if (strncmp(state, "running", 7) == 0 || strncmp(state, "healthy", 7) == 0 || strncmp(state, "Up", 2) == 0) {
        out.guestsRunning++;
      }
    }
  }
  return true;
}
