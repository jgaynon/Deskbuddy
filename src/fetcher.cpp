// Background task that does all network fetching, so downloads never freeze
// the screen or touch handling. It runs on core 0 (with the WiFi stack); the
// Arduino loop() with drawing and touch runs on core 1.
#include "app.h"

namespace {

volatile bool fetchAllRequested = true;
TaskHandle_t fetcherHandle = nullptr;
constexpr unsigned long CHECK_INTERVAL_MS = 500;  // how often to see whether a fetch is due

void fetcherTask(void*) {
  unsigned long lastCheckMs = 0;
  for (;;) {
    bool online = WiFi.status() == WL_CONNECTED && time(nullptr) > 1700000000;  // and the clock is set
    if (online) {
      bool checkNow = fetchAllRequested || millis() - lastCheckMs >= CHECK_INTERVAL_MS;
      if (fetchAllRequested) {
        fetchAllRequested = false;
        lastWeatherFetch = 0;
        lastKpFetch = 0;
        proxmoxRefreshNow();
        agileRefreshNow();
        piholeRefreshNow();
        homelabRefreshNow();
        customRefreshNow();
      }
      // The printer streams its updates, so it is serviced every time round;
      // everything else only needs checking twice a second.
      if (checkNow) {
        lastCheckMs = millis();
        ensureWeather();
        ensureKpIndex();
        ensureProxmox();
        ensureAgile();
        ensurePihole();
        ensureScrutiny();
        ensureDownloads();
        ensureCustomWidgets();
      }
      printerService();
    } else {
      printerDisconnect();
    }
    // A connected printer streams updates, so check for them often.
    vTaskDelay(pdMS_TO_TICKS(printerIsConnected() ? 20 : 250));
  }
}

}  // namespace

uint32_t fetcherStackFree() {
  return fetcherHandle ? uxTaskGetStackHighWaterMark(fetcherHandle) : 0;
}

void requestFetchAll() {
  fetchAllRequested = true;
}

void startBackgroundFetcher() {
  if (fetcherHandle) return;
  // TLS handshakes and JSON parsing need more than the default stack. 12 KB
  // leaves ~5 KB spare at the deepest seen (see /api/info diagnostics).
  xTaskCreatePinnedToCore(fetcherTask, "fetcher", 12288, nullptr, 1, &fetcherHandle, 0);
}
