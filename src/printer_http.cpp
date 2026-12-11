// 3D printers that are asked over HTTP: Klipper (through Moonraker, the server
// behind Mainsail and Fluidd) and OctoPrint. printer.cpp decides when to ask and
// what to do with the answer. Runs in the fetch task.
#include "app.h"

namespace {

// "parts/Benchy.gcode" -> "Benchy"
void jobNameFromFile(const char* file, char* out, size_t size) {
  const char* slash = strrchr(file, '/');
  strlcpy(out, slash ? slash + 1 : file, size);
  char* dot = strrchr(out, '.');
  if (dot && (strcasecmp(dot, ".gcode") == 0 || strcasecmp(dot, ".gco") == 0 || strcasecmp(dot, ".g") == 0)) *dot = 0;
}

// The current file's print time and layer count, as worked out by the slicer.
char metaFile[96] = "";
float metaSeconds = 0;
int metaLayers = 0;

void loadMoonrakerMetadata(const char* base, const char* key, const char* file) {
  if (strncmp(file, metaFile, sizeof(metaFile) - 1) == 0) return;
  strlcpy(metaFile, file, sizeof(metaFile));
  metaSeconds = 0;
  metaLayers = 0;
  String url = String(base) + "/server/files/metadata?filename=" + urlEncode(file);
  JsonDocument filter;
  filter["result"]["estimated_time"] = true;
  filter["result"]["layer_count"] = true;
  JsonDocument doc;
  if (httpGetJson(url.c_str(), doc, key, &filter, "X-Api-Key") != HTTP_CODE_OK) return;  // only nice to have
  metaSeconds = doc["result"]["estimated_time"] | 0.0f;
  metaLayers = doc["result"]["layer_count"] | 0;
}

}  // namespace

//   GET /printer/objects/query?print_stats&display_status&...
//   GET /server/files/metadata?filename=...  (once per print)
bool moonrakerPoll(const IntegrationConfig& cfg, PrinterStatus& out, const char*& problem) {
  char base[80];
  httpBaseUrl(cfg.printerHost, base, sizeof(base));
  String url = String(base) + "/printer/objects/query?print_stats&display_status&virtual_sdcard=progress"
                              "&extruder=temperature&heater_bed=temperature";
  JsonDocument filter;
  JsonObject f = filter["result"]["status"].to<JsonObject>();
  for (const char* field : {"state", "filename", "print_duration", "info"}) f["print_stats"][field] = true;
  f["display_status"]["progress"] = true;
  f["virtual_sdcard"]["progress"] = true;
  f["extruder"]["temperature"] = true;
  f["heater_bed"]["temperature"] = true;
  JsonDocument doc;
  int code = httpGetJson(url.c_str(), doc, cfg.printerSecret, &filter, "X-Api-Key");
  JsonObjectConst s = doc["result"]["status"];
  if (code != HTTP_CODE_OK || s["print_stats"]["state"].isNull()) {
    problem = code == 401 || code == 403 ? "API key refused"
            : code == 503                ? "Klipper not ready"
            : code == 404                ? "Not Moonraker"
            : code < 0 && code != HTTP_JSON_BAD_REPLY ? "Printer offline" : "Bad reply";
    return false;
  }

  const char* state = s["print_stats"]["state"] | "";
  const char* file = s["print_stats"]["filename"] | "";
  strlcpy(out.state,
          strcmp(state, "printing") == 0    ? "RUNNING"
          : strcmp(state, "paused") == 0    ? "PAUSE"
          : strcmp(state, "complete") == 0  ? "FINISH"
          : strcmp(state, "cancelled") == 0 ? "CANCELLED"
          : strcmp(state, "error") == 0     ? "FAILED" : "IDLE",
          sizeof(out.state));
  jobNameFromFile(file, out.job, sizeof(out.job));
  out.nozzleC = s["extruder"]["temperature"] | NAN;
  out.bedC = s["heater_bed"]["temperature"] | NAN;  // a printer may have no heated bed
  float progress = s["display_status"]["progress"] | (s["virtual_sdcard"]["progress"] | 0.0f);
  out.percent = constrain((int)(progress * 100.0f + 0.05f), 0, 100);

  if (printerJobActive(out.state) && file[0]) {
    loadMoonrakerMetadata(base, cfg.printerSecret, file);
    // What the slicer expected, or once that has run out, the pace so far.
    float spent = s["print_stats"]["print_duration"] | 0.0f;
    float left = metaSeconds - spent;
    if (left <= 0 && progress > 0.02f) left = spent / progress - spent;
    out.remainingMin = left > 0 ? (int)ceilf(left / 60.0f) : 0;
    out.layer = s["print_stats"]["info"]["current_layer"] | 0;  // only if the slicer sends it
    if (out.layer > 0) out.totalLayers = s["print_stats"]["info"]["total_layer"] | metaLayers;
  }
  return true;
}

//   GET /api/job      state, file, progress
//   GET /api/printer  temperatures; 409 when OctoPrint isn't connected to the printer
bool octoprintPoll(const IntegrationConfig& cfg, PrinterStatus& out, const char*& problem) {
  char base[80];
  httpBaseUrl(cfg.printerHost, base, sizeof(base));
  JsonDocument filter;
  filter["state"] = true;
  filter["job"]["file"]["display"] = true;
  filter["job"]["file"]["name"] = true;
  filter["progress"]["completion"] = true;
  filter["progress"]["printTimeLeft"] = true;
  JsonDocument job;
  int code = httpGetJson((String(base) + "/api/job").c_str(), job, cfg.printerSecret, &filter, "X-Api-Key");
  if (code != HTTP_CODE_OK) {
    problem = code == 401 || code == 403 ? "API key refused"
            : code == 404                ? "Not OctoPrint"
            : code < 0 && code != HTTP_JSON_BAD_REPLY ? "OctoPrint offline" : "Bad reply";
    return false;
  }

  const char* state = job["state"] | "";
  float completion = job["progress"]["completion"] | 0.0f;  // percent
  bool failed = strncmp(state, "Error", 5) == 0 || strncmp(state, "Offline after error", 19) == 0;
  const char* file = job["job"]["file"]["display"] | (job["job"]["file"]["name"] | "");
  jobNameFromFile(file, out.job, sizeof(out.job));
  out.percent = constrain((int)completion, 0, 100);
  out.remainingMin = (int)ceilf((job["progress"]["printTimeLeft"] | 0.0f) / 60.0f);
  if (strncmp(state, "Printing", 8) == 0 || strncmp(state, "Finishing", 9) == 0 || strcmp(state, "Resuming") == 0) {
    strlcpy(out.state, "RUNNING", sizeof(out.state));
  } else if (strcmp(state, "Paused") == 0 || strcmp(state, "Pausing") == 0) {
    strlcpy(out.state, "PAUSE", sizeof(out.state));
  } else if (strncmp(state, "Starting", 8) == 0) {
    strlcpy(out.state, "PREPARE", sizeof(out.state));
  } else if (strcmp(state, "Cancelling") == 0) {
    strlcpy(out.state, "CANCELLED", sizeof(out.state));
  } else if (failed) {
    strlcpy(out.state, "FAILED", sizeof(out.state));
  } else if (file[0] && completion >= 100.0f) {
    strlcpy(out.state, "FINISH", sizeof(out.state));  // until another file is chosen
  } else {
    strlcpy(out.state, "IDLE", sizeof(out.state));
  }

  JsonDocument tempFilter;
  tempFilter["temperature"]["tool0"]["actual"] = true;
  tempFilter["temperature"]["bed"]["actual"] = true;
  JsonDocument temps;
  code = httpGetJson((String(base) + "/api/printer?exclude=sd,state").c_str(), temps, cfg.printerSecret, &tempFilter, "X-Api-Key");
  if (code == 409 && !failed) {
    problem = "Printer offline";
    return false;
  }
  out.nozzleC = temps["temperature"]["tool0"]["actual"] | NAN;
  out.bedC = temps["temperature"]["bed"]["actual"] | NAN;
  return true;
}
