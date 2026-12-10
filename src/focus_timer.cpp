// Focus timer state machine.
#include "app.h"

int sanitizeTimerMinutes(int value) {
  return constrain(value, 1, 180);
}

void resetFocusTimer() {
  focusTimerRunning = false;
  focusTimerFinished = false;
  focusMenuOpen = false;
  alertDialogOpen = false;
  focusEndMs = 0;
  focusDurationSec = 0;
  focusRemainingSec = 0;
  cacheFocusTimer = 0;
  clearWidgetCaches();
  cacheTimerMenu = 0;
  cacheAlert = 0;
  cacheAlertCountdown = 0;
  cacheAlertFlash = 0;
}

void startFocusTimer(unsigned long minutes) {
  focusDurationSec = minutes * 60UL;
  focusRemainingSec = focusDurationSec;
  focusEndMs = millis() + (focusDurationSec * 1000UL);
  focusTimerRunning = true;
  focusTimerFinished = false;
  focusMenuOpen = false;
  alertDialogOpen = false;
  cacheFocusTimer = 0;
  clearWidgetCaches();
  cacheTimerMenu = 0;
  cacheAlert = 0;
  cacheAlertCountdown = 0;
  cacheAlertFlash = 0;
}

void dismissAlertDialog() {
  if (!alertDialogOpen) return;
  alertDialogOpen = false;
  alertDialogStartedMs = 0;
  cacheAlert = 0;
  cacheAlertCountdown = 0;
  cacheAlertFlash = 0;
  if (!sleepDimmed && !sleepOff) setBacklight(BL_FULL);
  pageDirty = true;
}

// Full-screen pop-up (timer done, print finished...). Closes on a tap or after
// ALERT_DIALOG_MS.
void openAlertDialog(const char* title, const char* detail, EventKind kind) {
  logEvent(kind, detail[0] ? "%s: %s" : "%s", title, detail);
  strlcpy(alertTitle, title, sizeof(alertTitle));
  strlcpy(alertDetail, detail, sizeof(alertDetail));
  alertDialogOpen = true;
  alertDialogStartedMs = millis();
  cacheAlert = 0;
  cacheAlertCountdown = 0;
  wakeDisplay();
}

void openTimerDoneDialog() {
  openAlertDialog("Timer complete", formatElapsedText(focusDurationSec).c_str(), EV_OK);
}

void updateFocusTimerState() {
  if (!focusTimerRunning) return;

  unsigned long now = millis();
  if ((long)(focusEndMs - now) <= 0) {
    focusRemainingSec = 0;
    focusTimerRunning = false;
    focusTimerFinished = true;
    focusMenuOpen = false;
    cacheFocusTimer = 0;
    clearWidgetCaches();
    cacheTimerMenu = 0;
    openTimerDoneDialog();
    return;
  }

  unsigned long remainingMs = focusEndMs - now;
  unsigned long nextRemainingSec = (remainingMs + 999UL) / 1000UL;
  if (nextRemainingSec != focusRemainingSec) {
    focusRemainingSec = nextRemainingSec;
    cacheFocusTimer = 0;
    clearWidgetCaches();
  }
}

void updateAlertDialogState() {
  if (!alertDialogOpen) return;
  if (millis() - alertDialogStartedMs >= ALERT_DIALOG_MS) {
    dismissAlertDialog();
  }
}
