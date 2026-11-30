// Background task that does all network fetching, so downloads never freeze
// the screen or touch handling. It runs on core 0 (with the WiFi stack); the
// Arduino loop() with drawing and touch runs on core 1.
#include "app.h"

namespace {

volatile bool fetchAllRequested = true;
TaskHandle_t fetcherHandle = nullptr;

void fetcherTask(void*) {
  for (;;) {
    bool online = WiFi.status() == WL_CONNECTED && time(nullptr) > 1700000000;  // and the clock is set
    if (online) {
      if (fetchAllRequested) {
        fetchAllRequested = false;
        lastWeatherFetch = 0;
        lastKpFetch = 0;
        proxmoxRefreshNow();
        agileRefreshNow();
        piholeRefreshNow();
        homelabRefreshNow();
      }
      ensureWeather();
      ensureKpIndex();
      ensureProxmox();
      ensureAgile();
      ensurePihole();
      ensureScrutiny();
      ensureDownloads();
      printerService();
    } else {
      printerDisconnect();
    }
    // A connected printer streams updates, so check for them often.
    vTaskDelay(pdMS_TO_TICKS(printerIsConnected() ? 20 : 250));
  }
}

}  // namespace

void requestFetchAll() {
  fetchAllRequested = true;
}

void startBackgroundFetcher() {
  if (fetcherHandle) return;
  // 16 KB of stack: TLS handshakes and JSON parsing need more than the default.
  xTaskCreatePinnedToCore(fetcherTask, "fetcher", 16384, nullptr, 1, &fetcherHandle, 0);
}
