// Entry point: setup() and loop().
#include "app.h"

// =========================================================
// SETUP / LOOP
// =========================================================
void waitForNtpTime() {
  time_t now = time(nullptr);
  unsigned long t0 = millis();
  while (now < 1700000000 && millis() - t0 < 10000) {
    delay(200);
    now = time(nullptr);
  }
}

// Shows a pending pop-up from the fetch task: print finished/failed, ZFS pool
// problem, failing disk, failed download.
void showPendingAlerts() {
  char title[sizeof(alertTitle)];
  char detail[sizeof(alertDetail)];
  if (takePrinterAlert(title, sizeof(title), detail, sizeof(detail))) openAlertDialog(title, detail);
  else if (takePveAlert(title, sizeof(title), detail, sizeof(detail))) openAlertDialog(title, detail);
  else if (takeDiskAlert(title, sizeof(title), detail, sizeof(detail))) openAlertDialog(title, detail);
  else if (takeDownloadAlert(title, sizeof(title), detail, sizeof(detail))) openAlertDialog(title, detail);
}

void setup() {
  Serial.begin(115200);
  dataMutex = xSemaphoreCreateMutex();

  pinMode(BACKLIGHT_PIN, OUTPUT);
  analogWrite(BACKLIGHT_PIN, BL_FULL);
  pinMode(AUX_POWER_PIN, OUTPUT);
  digitalWrite(AUX_POWER_PIN, HIGH);

  loadStoredSettings();
  setBacklight(BL_FULL);
  lastInteractionMs = millis();

  delay(200);

  tft.init();
  tft.setRotation(ROT);
  tft.invertDisplay(INV);
  tft.setSwapBytes(true);

  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  drawText(tft, "Booting Deskbuddy...", 10, 10, TEXT_BODY);

  touchSPI.begin(T_SCK, T_MISO, T_MOSI);
  pinMode(TOUCH_CS_PIN, OUTPUT);
  digitalWrite(TOUCH_CS_PIN, HIGH);
  ts.begin(touchSPI);
  ts.setRotation(ROT);

  drawText(tft, "Connecting WiFi...", 10, 34, TEXT_BODY);
  connectWiFiAtBoot();

  drawText(tft, "Syncing time...", 10, 58, TEXT_BODY);
  configTzTime(timezonePosixByKey(timezoneKey),
               "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  waitForNtpTime();

  setupWebServer();
  startBackgroundFetcher();  // weather, Kp, Proxmox and the printer, off the UI thread

  pageDirty = true;
  dataDirty = true;
  notesDirty = true;

  drawCurrentPageFull();
  updateCurrentPageDynamic();

  lastClockTick = millis();
  lastScreenChangeMs = millis();
}

void loop() {
  server.handleClient();
  handleNetworkServices();
  updateWiFiConnectionState();
  confirmOtaImageWhenHealthy();
  updateFocusTimerState();
  updateAlertDialogState();
  showPendingAlerts();
  updateScreenRotation();
  handleAutoSleep();

  int tx = 0, ty = 0;
  if (touchNewPress(tx, ty)) {
    lastInteractionMs = millis();

    if (sleepOff) {
      if (manualDimMode) {
        sleepOff = false;
        sleepDimmed = true;
        setBacklight(BL_DIM);
        pageDirty = true;
      } else {
        wakeDisplay();
      }
      return;
    }

    if (handleAlertTouch(tx, ty)) {
      return;
    }

    if (tx >= SCREEN_W - 36 && ty <= TOPBAR_H) {
      toggleSleepMode();
      pageDirty = true;
    } else {
      if (sleepDimmed) {
        if (!manualDimMode) {
          wakeDisplay();
        } else {
          if (!handleHomeTouch(tx, ty) && !handleStatusTouch(tx, ty)) {
            handleNavTouch(tx, ty);
          }
        }
      } else {
        if (!handleHomeTouch(tx, ty) && !handleStatusTouch(tx, ty)) {
          handleNavTouch(tx, ty);
        }
      }
    }
  }

  if (pageDirty || lastDrawnPage != currentPage) {
    drawCurrentPageFull();
    updateCurrentPageDynamic();
    pageDirty = false;
    dataDirty = false;
  }

  if (millis() - lastClockTick >= CLOCK_TICK_MS) {
    lastClockTick = millis();
    updateCurrentPageDynamic();
    dataDirty = false;
  }

  delay(10);
}
