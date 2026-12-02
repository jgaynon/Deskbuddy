// Pages (widget screens, Notes, Status), pop-ups, touch handling and navigation.
#include "app.h"

void drawFocusMenuOverlay(bool force) {
  String combined = String(focusTimerRunning ? 1 : 0) + "|" + String(focusTimerFinished ? 1 : 0) +
                    "|" + String(COL_PANEL_ALT) + "|" + String(COL_PANEL) + "|" + String(COL_ACCENT);
  if (!force && textHash(combined) == cacheTimerMenu) return;
  cacheTimerMenu = textHash(combined);

  // The button positions must match handleFocusMenuTouch.
  drawBackground();
  gfx->fillRoundRect(TIMER_MENU_X, TIMER_MENU_Y, TIMER_MENU_W, TIMER_MENU_H, 14, COL_PANEL);
  gfx->drawRoundRect(TIMER_MENU_X, TIMER_MENU_Y, TIMER_MENU_W, TIMER_MENU_H, 14, COL_STROKE);

  gfx->setTextDatum(TL_DATUM);
  gfx->setTextColor(COL_TEXT, COL_PANEL);
  drawText(*gfx, "Start a timer", TIMER_MENU_X + 14, TIMER_MENU_Y + 12, TEXT_BODY);
  gfx->setTextColor(COL_DIM, COL_PANEL);
  drawText(*gfx, "How long?", TIMER_MENU_X + 14, TIMER_MENU_Y + 30, TEXT_BODY);

  const int btnW = 74;
  const int btnH = 28;
  const int col1X = TIMER_MENU_X + 14;
  const int col2X = TIMER_MENU_X + 112;
  const int row1Y = TIMER_MENU_Y + 54;
  const int row2Y = TIMER_MENU_Y + 88;
  const int row3Y = TIMER_MENU_Y + 122;

  String labels[6];
  const int xs[] = {col1X, col2X, col1X, col2X, col1X, col2X};
  const int ys[] = {row1Y, row1Y, row2Y, row2Y, row3Y, row3Y};
  for (int i = 0; i < 6; i++) {
    labels[i] = String(timerPresetMin[i]) + " min";
  }

  const uint16_t btnFill = tint(COL_ACCENT, COL_PANEL, 48);
  for (int i = 0; i < 6; i++) {
    gfx->fillRoundRect(xs[i], ys[i], btnW, btnH, btnH / 2, btnFill);
    gfx->setTextColor(COL_TEXT, btnFill);
    drawTextCentre(*gfx, labels[i].c_str(), xs[i] + btnW / 2, ys[i] + 6, TEXT_BODY);
  }

  const int actionY = TIMER_MENU_Y + 160;
  const int actionW = 152;
  const int actionX = TIMER_MENU_X + 24;
  const char* actionLabel = focusTimerRunning ? "Stop" : (focusTimerFinished ? "Reset" : nullptr);
  uint16_t actionColor = focusTimerRunning ? COL_RED : COL_ACCENT;

  if (actionLabel) {
    uint16_t fill = tint(actionColor, COL_PANEL, 72);
    gfx->fillRoundRect(actionX, actionY - 4, actionW, 26, 13, fill);
    gfx->setTextColor(actionColor, fill);
    drawTextCentre(*gfx, actionLabel, actionX + actionW / 2, actionY + 1, TEXT_BODY);
  } else {
    gfx->setTextColor(COL_DIM, COL_PANEL);
    drawTextCentre(*gfx, "Tap outside to close", TIMER_MENU_X + TIMER_MENU_W / 2, TIMER_MENU_Y + TIMER_MENU_H - 24, TEXT_BODY);
  }
}

void drawAlertOverlay(bool force) {
  if (!alertDialogOpen) return;

  unsigned long elapsedMs = millis() - alertDialogStartedMs;
  unsigned long leftMs = elapsedMs >= ALERT_DIALOG_MS ? 0 : ALERT_DIALOG_MS - elapsedMs;
  String countdown = String((leftMs + 999UL) / 1000UL) + "s";
  bool flashOn = flashModeEnabled && ((millis() / 300UL) % 2UL == 0);
  setBacklight(flashModeEnabled ? (flashOn ? FLASH_BL_HIGH : FLASH_BL_LOW) : BL_FULL);
  String combined = String(alertTitle) + "|" + alertDetail + "|" + String(COL_PANEL_ALT) + "|" +
                    String(COL_ACCENT) + "|" + String(COL_TEXT);
  String flashKey = String(flashOn ? 1 : 0);
  if (force || textHash(combined) != cacheAlert || textHash(flashKey) != cacheAlertFlash) {
    cacheAlert = textHash(combined);
    cacheAlertFlash = textHash(flashKey);
    cacheAlertCountdown = 0;

    // A panel with an accent tab on top, the title (large when it fits), the
    // detail, and under a divider the hint and the seconds until it closes.
    if (flashOn) gfx->fillRect(0, 0, SCREEN_W, SCREEN_H, COL_ACCENT);
    else drawBackground();
    gfx->fillRoundRect(ALERT_X, ALERT_Y, ALERT_W, ALERT_H, 14, COL_PANEL);
    gfx->drawRoundRect(ALERT_X, ALERT_Y, ALERT_W, ALERT_H, 14, flashOn ? TFT_WHITE : COL_STROKE);
    gfx->fillRoundRect(ALERT_X + ALERT_W / 2 - 16, ALERT_Y + 8, 32, 4, 2, COL_ACCENT);

    const int cx = ALERT_X + ALERT_W / 2;
    gfx->setTextDatum(TC_DATUM);
    gfx->setTextColor(COL_TEXT, COL_PANEL);
    if (measureText(*gfx, alertTitle, TEXT_VALUE) <= ALERT_W - 24) drawText(*gfx, alertTitle, cx, ALERT_Y + 20, TEXT_VALUE);
    else drawText(*gfx, fitText(*gfx, alertTitle, TEXT_BODY, ALERT_W - 24), cx, ALERT_Y + 25, TEXT_BODY);
    gfx->setTextColor(COL_ACCENT, COL_PANEL);
    drawText(*gfx, fitText(*gfx, alertDetail, TEXT_BODY, ALERT_W - 24), cx, ALERT_Y + 50, TEXT_BODY);
    gfx->drawFastHLine(ALERT_X + 14, ALERT_Y + 76, ALERT_W - 28, COL_STROKE);
    gfx->setTextDatum(TL_DATUM);
    gfx->setTextColor(COL_DIM, COL_PANEL);
    drawText(*gfx, "Tap to dismiss", ALERT_X + 14, ALERT_Y + 84, TEXT_BODY);
  }

  if (force || textHash(countdown) != cacheAlertCountdown) {
    cacheAlertCountdown = textHash(countdown);
    gfx->fillRect(ALERT_X + ALERT_W - 56, ALERT_Y + 82, 42, 18, COL_PANEL);
    gfx->setTextDatum(TR_DATUM);
    gfx->setTextColor(COL_DIM, COL_PANEL);
    drawText(*gfx, countdown, ALERT_X + ALERT_W - 14, ALERT_Y + 84, TEXT_BODY);
    gfx->setTextDatum(TL_DATUM);
  }
}

// =========================================================
// WIDGET SCREENS (the Home page)
// =========================================================
int activeScreenCount() {
  int count = 0;
  for (int i = 0; i < SCREEN_COUNT; i++) {
    if (i == 0 || screenHasWidgets(i)) count++;
  }
  return count;
}

// Small dots between the widgets and the nav bar: one per screen, the current one filled.
void drawScreenDots() {
  int count = activeScreenCount();
  if (count < 2) return;
  const int spacing = 14;
  int x = SCREEN_W / 2 - (count - 1) * spacing / 2;
  const int y = PAGE_ROW3_Y + HOME_WIDGET_H + 4;
  for (int i = 0; i < SCREEN_COUNT; i++) {
    if (i != 0 && !screenHasWidgets(i)) continue;
    if (i == currentScreen) gfx->fillRoundRect(x - 5, y - 2, 11, 5, 2, COL_ACCENT);
    else gfx->fillCircle(x, y, 2, COL_STROKE);
    x += spacing;
  }
}

// Moves to the next screen that has widgets (screen 1 always counts).
void nextScreen() {
  for (int step = 1; step <= SCREEN_COUNT; step++) {
    int candidate = (currentScreen + step) % SCREEN_COUNT;
    if (candidate == 0 || screenHasWidgets(candidate)) {
      if (candidate != currentScreen) {
        currentScreen = candidate;
        pageDirty = true;
      }
      break;
    }
  }
  lastScreenChangeMs = millis();
}

// Auto-rotate (settings page), paused for a while after any touch.
void updateScreenRotation() {
  if (screenRotateSec <= 0 || currentPage != PAGE_HOME) return;
  if (focusMenuOpen || alertDialogOpen || sleepOff) return;
  unsigned long now = millis();
  if (now - lastInteractionMs < 30000UL) return;
  if (now - lastScreenChangeMs < (unsigned long)screenRotateSec * 1000UL) return;
  nextScreen();
}

void drawHomePageFull() {
  if (currentScreen < 0 || currentScreen >= SCREEN_COUNT || (currentScreen != 0 && !screenHasWidgets(currentScreen))) {
    currentScreen = 0;
  }
  drawBackground();
  drawTopBar(screenTitle(currentScreen));
  drawNavBar();
  drawScreenDots();

  cacheFocusTimer = 0;
  clearWidgetCaches();

  pageDirty = false;
  lastDrawnPage = PAGE_HOME;

  drawScreenWidgets(true);
  if (focusMenuOpen) drawFocusMenuOverlay(true);
  if (alertDialogOpen) drawAlertOverlay(true);
}

void updateHomeDynamic() {
  if (alertDialogOpen) {
    drawAlertOverlay(false);
    return;
  }

  if (focusMenuOpen) {
    drawFocusMenuOverlay(false);
    return;
  }

  drawScreenWidgets(false);
}

void drawNotesPageFull() {
  drawBackground();
  drawTopBar("Notes");
  drawNavBar();

  drawCard(8, 42, 224, 226);

  pageDirty = false;
  lastDrawnPage = PAGE_NOTES;
  lastNotesText = 0;
}

void updateNotesDynamic() {
  if (textHash(notesText) != lastNotesText || notesDirty) {
    gfx->fillRect(18, 54, 204, 196, COL_PANEL);
    drawWrappedTextLimited(18, 54, 198, notesText, 2, COL_TEXT, COL_PANEL, 12);
    lastNotesText = textHash(notesText);
    notesDirty = false;
  }
}

void drawStatusPageFull() {
  drawBackground();
  drawTopBar("Status");
  drawNavBar();

  pageDirty = false;
  lastDrawnPage = PAGE_STATUS;

  lastWifiText = 0;
  lastSignalText = 0;
  lastIpText = 0;
  lastUptimeText = 0;
  lastNetworkToggleText = 0;
}

namespace {

// One Status card, drawn like a widget: a label, a big value with an optional
// unit after it, and a bottom line.
void drawStatusCard(int x, int y, int w, const char* label, const String& value, const String& unit,
                    uint16_t valueColor, const String& detail, uint16_t detailColor) {
  makeSpriteCard(sprSmall, w, PAGE_WIDGET_H);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  drawText(sprSmall, label, 10, CARD_TITLE_Y, TEXT_CAPTION);
  int unitW = unit.length() ? measureText(sprSmall, unit, TEXT_BODY) + 4 : 0;
  int valueW = drawBigValue(sprSmall, value, 10, CARD_VALUE_Y, w - 20 - unitW, valueColor);
  if (unit.length()) {
    sprSmall.setTextColor(COL_DIM, COL_PANEL);
    drawText(sprSmall, unit, 10 + valueW + 4, CARD_VALUE_Y + CARD_UNIT_DY, TEXT_BODY);
  }
  drawCardDetail(sprSmall, detail, 10, CARD_DETAIL_Y, w - 20, detailColor);
  pushSpriteAndDelete(sprSmall, x, y);
}

// The WiFi radio card: On/Off and a switch (the whole card toggles it).
void drawNetworkCard(int x, int y, int w) {
  makeSpriteCard(sprSmall, w, PAGE_WIDGET_H);
  sprSmall.setTextDatum(TL_DATUM);
  sprSmall.setTextColor(COL_DIM, COL_PANEL);
  drawText(sprSmall, "WiFi radio", 10, CARD_TITLE_Y, TEXT_CAPTION);
  drawBigValue(sprSmall, wifiEnabled ? "On" : "Off", 10, CARD_VALUE_Y, 50, wifiEnabled ? COL_TEXT : COL_DIM);
  const int sw = 40, sh = 22, sx = w - 10 - sw, sy = CARD_VALUE_Y;
  sprSmall.fillRoundRect(sx, sy, sw, sh, sh / 2, wifiEnabled ? COL_ACCENT : tint(COL_STROKE, COL_PANEL, 200));
  sprSmall.fillCircle(wifiEnabled ? sx + sw - sh / 2 : sx + sh / 2, sy + sh / 2, sh / 2 - 3,
                      wifiEnabled ? TFT_WHITE : COL_DIM);
  drawCardDetail(sprSmall, "Tap to switch", 10, CARD_DETAIL_Y, w - 20, COL_DIM);
  pushSpriteAndDelete(sprSmall, x, y);
}

const char* signalQuality(int rssi, uint16_t& color) {
  if (rssi >= -55) { color = COL_GREEN; return "Excellent"; }
  if (rssi >= -67) { color = COL_ACCENT; return "Good"; }
  if (rssi >= -75) { color = COL_YELLOW; return "Fair"; }
  color = COL_RED;
  return "Weak";
}

}  // namespace

void updateStatusDynamic() {
  bool online = wifiEnabled && WiFi.status() == WL_CONNECTED;

  String ssid = online ? WiFi.SSID() : String(wifiEnabled ? "Not connected" : "Radio off");
  String w = wifiStatusText() + "|" + ssid;
  if (textHash(w) != lastWifiText) {
    drawStatusCard(8, PAGE_ROW1_Y, 108, "WiFi", wifiStatusText(), "", statusColor(), ssid, COL_DIM);
    if (!spriteAllocFailed) lastWifiText = textHash(w);  // else try again next time
    spriteAllocFailed = false;
  }

  int rssi = online ? WiFi.RSSI() : 0;
  if (textHash(String(rssi)) != lastSignalText) {
    uint16_t color = COL_DIM;
    String quality = online ? String(signalQuality(rssi, color)) : String("No signal");
    drawStatusCard(124, PAGE_ROW1_Y, 108, "Signal", online ? String(rssi) : String("--"), "dBm",
                   online ? COL_TEXT : COL_DIM, quality, color);
    if (!spriteAllocFailed) lastSignalText = textHash(String(rssi));  // else try again next time
    spriteAllocFailed = false;
  }

  String ip = ipText();
  if (textHash(ip) != lastIpText) {
    if (online) {
      drawStatusCard(8, PAGE_ROW2_Y, 224, "IP address", ip, "", COL_TEXT, String(DEVICE_HOSTNAME) + ".local",
                     COL_ACCENT);
    } else {
      drawStatusCard(8, PAGE_ROW2_Y, 224, "IP address", "--", "", COL_DIM,
                     wifiEnabled ? "Tap here for WiFi setup" : "WiFi is off", wifiEnabled ? COL_ACCENT : COL_DIM);
    }
    if (!spriteAllocFailed) lastIpText = textHash(ip);  // else try again next time
    spriteAllocFailed = false;
  }

  String up = uptimeText();
  String upCombined = up + "|" + lastSyncText();
  if (textHash(upCombined) != lastUptimeText) {
    drawStatusCard(8, PAGE_ROW3_Y, 108, "Uptime", up, "", COL_TEXT, "Event log >", COL_ACCENT);
    if (!spriteAllocFailed) lastUptimeText = textHash(upCombined);  // else try again next time
    spriteAllocFailed = false;
  }

  String networkLabel = wifiEnabled ? "on" : "off";
  if (textHash(networkLabel) != lastNetworkToggleText) {
    drawNetworkCard(124, PAGE_ROW3_Y, 108);
    if (!spriteAllocFailed) lastNetworkToggleText = textHash(networkLabel);  // else try again next time
    spriteAllocFailed = false;
  }
}

void drawCurrentPageFull() {
  if (currentPage == PAGE_ENERGY && !agileConfigured()) currentPage = PAGE_HOME;
  switch (currentPage) {
    case PAGE_HOME:    drawHomePageFull(); break;
    case PAGE_NOTES:   drawNotesPageFull(); break;
    case PAGE_STATUS:  drawStatusPageFull(); break;
    case PAGE_ENERGY:  drawEnergyPageFull(); break;
    case PAGE_LOG:     drawLogPageFull(); break;
    case PAGE_MUSIC:   drawMusicPageFull(); break;
  }

  if (focusMenuOpen && currentPage == PAGE_HOME) drawFocusMenuOverlay(true);
  if (alertDialogOpen) drawAlertOverlay(true);
}

void updateCurrentPageDynamic() {
  if (alertDialogOpen) {
    drawAlertOverlay(false);
    return;
  }

  if (focusMenuOpen && currentPage == PAGE_HOME) {
    drawFocusMenuOverlay(false);
    return;
  }

  // A small clock in the title bar whenever no clock widget is on screen.
  bool clockWidgetShown = false;
  if (currentPage == PAGE_HOME) {
    for (HomeWidgetType cell : screens[currentScreen].cells) clockWidgetShown = clockWidgetShown || cell == HOME_WIDGET_CLOCK;
  }
  updateTopBarClock(!clockWidgetShown);

  switch (currentPage) {
    case PAGE_HOME:    updateHomeDynamic(); break;
    case PAGE_NOTES:   updateNotesDynamic(); break;
    case PAGE_STATUS:  updateStatusDynamic(); break;
    case PAGE_ENERGY:  updateEnergyDynamic(); break;
    case PAGE_LOG:     updateLogDynamic(); break;
    case PAGE_MUSIC:   updateMusicDynamic(); break;
  }
}

bool handleFocusMenuTouch(int x, int y) {
  if (!focusMenuOpen) return false;

  if (x < TIMER_MENU_X || x >= TIMER_MENU_X + TIMER_MENU_W || y < TIMER_MENU_Y || y >= TIMER_MENU_Y + TIMER_MENU_H) {
    focusMenuOpen = false;
    cacheTimerMenu = 0;
    pageDirty = true;
    return true;
  }

  struct ButtonHit {
    int x;
    int y;
    int w;
    int h;
    int minutes;
  };

  const ButtonHit buttons[] = {
    {34, 124, 74, 28, timerPresetMin[0]},
    {132, 124, 74, 28, timerPresetMin[1]},
    {34, 158, 74, 28, timerPresetMin[2]},
    {132, 158, 74, 28, timerPresetMin[3]},
    {34, 192, 74, 28, timerPresetMin[4]},
    {132, 192, 74, 28, timerPresetMin[5]}
  };

  for (const ButtonHit& btn : buttons) {
    if (x >= btn.x && x < btn.x + btn.w && y >= btn.y && y < btn.y + btn.h) {
      startFocusTimer(btn.minutes);
      pageDirty = true;
      return true;
    }
  }

  if ((focusTimerRunning || focusTimerFinished) && x >= 44 && x < 196 && y >= 224 && y < 250) {
    if (focusTimerRunning || focusTimerFinished) {
      resetFocusTimer();
    } else {
      focusMenuOpen = false;
      cacheTimerMenu = 0;
    }
    pageDirty = true;
    return true;
  }

  return true;
}

bool handleHomeTouch(int x, int y) {
  if (currentPage != PAGE_HOME) return false;

  if (focusMenuOpen) return handleFocusMenuTouch(x, y);

  // The top bar (left of the sleep button) moves to the next screen.
  if (y < TOPBAR_H) {
    nextScreen();
    return true;
  }

  // A Timer widget opens the timer menu.
  const ScreenConfig& screen = screens[currentScreen];
  for (int cell = 0; cell < CELLS_PER_SCREEN; cell++) {
    if (screen.cells[cell] != HOME_WIDGET_TIMER) continue;
    if (cell % 2 == 1 && isWideWidget(screen.cells[cell - 1])) continue;

    int cellX, cellY, cellW, cellH;
    getCellRect(cell, false, cellX, cellY, cellW, cellH);
    if (x >= cellX && x < cellX + cellW && y >= cellY && y < cellY + cellH) {
      if (focusTimerFinished) {
        resetFocusTimer();
      } else {
        focusMenuOpen = true;
        cacheFocusTimer = 0;
        clearWidgetCaches();
        cacheTimerMenu = 0;
      }
      pageDirty = true;
      return true;
    }
  }

  // Widgets with a graph switch between their normal look and the graph.
  for (int cell = 0; cell < CELLS_PER_SCREEN; cell++) {
    if (!widgetHasGraph(screen.cells[cell])) continue;
    if (cell % 2 == 1 && isWideWidget(screen.cells[cell - 1])) continue;
    int cellX, cellY, cellW, cellH;
    getCellRect(cell, false, cellX, cellY, cellW, cellH);
    if (x >= cellX && x < cellX + cellW && y >= cellY && y < cellY + cellH) {
      toggleGraphCell(currentScreen, cell);
      cacheCells[cell] = 0;
      drawScreenWidgets(false);
      return true;
    }
  }

  return false;
}

bool handleAlertTouch(int x, int y) {
  (void)x;
  (void)y;
  if (!alertDialogOpen) return false;
  dismissAlertDialog();
  return true;
}

bool handleStatusTouch(int x, int y) {
  if (currentPage != PAGE_STATUS) return false;

  if (x >= 124 && x < 232 && y >= 198 && y < 268) {
    setWifiEnabled(!wifiEnabled);
    return true;
  }

  if (x >= 8 && x < 116 && y >= PAGE_ROW3_Y && y < PAGE_ROW3_Y + PAGE_WIDGET_H) {  // Uptime card
    currentPage = PAGE_LOG;
    pageDirty = true;
    return true;
  }

  // IP card: when WiFi is on but not connected, tapping it opens the setup portal.
  if (x >= 8 && x < 232 && y >= PAGE_ROW2_Y && y < PAGE_ROW2_Y + PAGE_WIDGET_H) {
    if (wifiEnabled && WiFi.status() != WL_CONNECTED) {
      runSetupPortalNow();
    }
    return true;
  }

  return false;
}

// =========================================================
// NAVIGATION
// =========================================================
// The nav bar: Home, Music while something is playing, Notes, Status, and
// Energy when Octopus Agile is set up. The event log shares Status's button.
namespace {
int buildNav(Page* out) {
  int n = 0;
  out[n++] = PAGE_HOME;
  if (mediaFresh() || currentPage == PAGE_MUSIC) out[n++] = PAGE_MUSIC;
  out[n++] = PAGE_NOTES;
  out[n++] = PAGE_STATUS;
  if (agileConfigured()) out[n++] = PAGE_ENERGY;
  return n;
}
}  // namespace

int navPageCount() {
  Page pages[NAV_MAX_BUTTONS];
  return buildNav(pages);
}

Page navPageAt(int index) {
  Page pages[NAV_MAX_BUTTONS];
  int n = buildNav(pages);
  return pages[constrain(index, 0, n - 1)];
}

bool navPageActive(Page page) {
  return currentPage == page || (page == PAGE_STATUS && currentPage == PAGE_LOG);
}

const char* navPageName(Page page) {
  switch (page) {
    case PAGE_HOME:   return "Home";
    case PAGE_NOTES:  return "Notes";
    case PAGE_STATUS: return "Status";
    case PAGE_MUSIC:  return "Music";
    default:          return "Energy";
  }
}

void handleNavTouch(int x, int y) {
  if (y < SCREEN_H - NAV_H) return;

  int count = navPageCount();
  int idx = x / (SCREEN_W / count);
  if (idx < 0 || idx >= count) return;

  Page newPage = navPageAt(idx);
  if (newPage == PAGE_HOME && currentPage == PAGE_HOME) {
    nextScreen();  // Home again: next widget screen
  } else if (newPage == PAGE_STATUS && (currentPage == PAGE_STATUS || currentPage == PAGE_LOG)) {
    currentPage = currentPage == PAGE_STATUS ? PAGE_LOG : PAGE_STATUS;  // Status again: the event log
    pageDirty = true;
  } else if (newPage != currentPage) {
    currentPage = newPage;
    lastScreenChangeMs = millis();
    pageDirty = true;
  }
}
