// PC stats pushed from the PC script (tools/ghostlight_usage.py) to POST /api/pc:
//   {"name":"MY-PC","cpu":14.1,"cpu_temp":70.1,"gpu":13,"gpu_temp":61,"ram":36.9}
// Every field is optional. Ghostlight keeps an hour of CPU and GPU load for the
// graph; time the PC was off shows as a gap.
#include "app.h"

PcStats pcStats = {false, "", NAN, NAN, NAN, NAN, NAN, 0};
uint8_t pcCpuHistory[PC_HISTORY];
uint8_t pcGpuHistory[PC_HISTORY];
int pcHistoryCount = 0;

namespace {

unsigned long lastSampleMs = 0;

uint8_t historyValue(float v) {
  return isnan(v) ? 255 : (uint8_t)constrain((int)lroundf(v), 0, 100);
}

void appendSample(uint8_t cpu, uint8_t gpu) {
  if (pcHistoryCount == PC_HISTORY) {
    memmove(pcCpuHistory, pcCpuHistory + 1, PC_HISTORY - 1);
    memmove(pcGpuHistory, pcGpuHistory + 1, PC_HISTORY - 1);
    pcHistoryCount--;
  }
  pcCpuHistory[pcHistoryCount] = cpu;
  pcGpuHistory[pcHistoryCount] = gpu;
  pcHistoryCount++;
}

void recordSample(float cpu, float gpu) {
  unsigned long now = millis();
  if (pcHistoryCount > 0) {
    unsigned long gap = now - lastSampleMs;
    if (gap < PC_SAMPLE_MS) return;
    // Periods without pushes (PC off or asleep) become gaps in the graph.
    unsigned long missing = min(gap / PC_SAMPLE_MS - 1, (unsigned long)PC_HISTORY);
    for (unsigned long i = 0; i < missing; i++) appendSample(255, 255);
  }
  appendSample(historyValue(cpu), historyValue(gpu));
  lastSampleMs = now;
}

float readPercent(JsonVariantConst v) {
  return v.is<float>() ? constrain(v.as<float>(), 0.0f, 100.0f) : NAN;
}

float readTemp(JsonVariantConst v) {
  return v.is<float>() ? constrain(v.as<float>(), -40.0f, 150.0f) : NAN;
}

}  // namespace

bool pcStatsFresh() {
  return pcStats.hasData && millis() - pcStats.receivedMs < PC_STALE_MS;
}

void handlePcPost() {
  if (devicePassword.length() > 0 && !server.authenticate(OTA_USER, devicePassword.c_str())) {
    server.requestAuthentication(BASIC_AUTH, "Ghostlight", "Device password required");
    return;
  }
  JsonDocument doc;
  if (!server.hasArg("plain") || deserializeJson(doc, server.arg("plain")) || !doc.is<JsonObject>()) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"invalid JSON\"}");
    return;
  }
  strlcpy(pcStats.name, doc["name"] | "PC", sizeof(pcStats.name));
  pcStats.cpu = readPercent(doc["cpu"]);
  pcStats.cpuTemp = readTemp(doc["cpu_temp"]);
  pcStats.gpu = readPercent(doc["gpu"]);
  pcStats.gpuTemp = readTemp(doc["gpu_temp"]);
  pcStats.ram = readPercent(doc["ram"]);
  pcStats.receivedMs = millis();
  pcStats.hasData = true;
  recordSample(pcStats.cpu, pcStats.gpu);
  server.send(200, "application/json", "{\"ok\":true}");
}
