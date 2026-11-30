// Pages (widget screens, Notes, Status), pop-ups, touch handling and navigation.
#include "app.h"

void drawFocusMenuOverlay(bool force) {
  String combined = String(focusTimerRunning ? 1 : 0) + "|" + String(focusTimerFinished ? 1 : 0) +
                    "|" + String(COL_PANEL_ALT) + "|" + String(COL_PANEL) + "|" + String(COL_ACCENT);
  if (!force && textHash(combined) == cacheTimerMenu) return;
  cacheTimerMenu = textHash(combined);

  tft.fillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  tft.fillRoundRect(TIMER_MENU_X, TIMER_MENU_Y, TIMER_MENU_W, TIMER_MENU_H, 12, COL_PANEL_ALT);
  tft.drawRoundRect(TIMER_MENU_X, TIMER_MENU_Y, TIMER_MENU_W, TIMER_MENU_H, 12, COL_ACCENT);

  tft.setTextColor(COL_TEXT, COL_PANEL_ALT);
  tft.drawString("Start timer", TIMER_MENU_X + 14, TIMER_MENU_Y + 12, 2);
  tft.setTextColor(COL_DIM, COL_PANEL_ALT);
  tft.drawString("Choose a session length", TIMER_MENU_X + 14, TIMER_MENU_Y + 34, 1);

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

  for (int i = 0; i < 6; i++) {
    tft.fillRoundRect(xs[i], ys[i], btnW, btnH, 8, COL_PANEL);
    tft.drawRoundRect(xs[i], ys[i], btnW, btnH, 8, COL_STROKE);
    tft.setTextColor(COL_TEXT, COL_PANEL);
    tft.drawCentreString(labels[i].c_str(), xs[i] + btnW / 2, ys[i] + 7, 2);
  }

  const int actionY = TIMER_MENU_Y + 160;
  const int actionW = 152;
  const int actionX = TIMER_MENU_X + 24;
  const char* actionLabel = focusTimerRunning ? "Stop" : (focusTimerFinished ? "Reset" : nullptr);
  uint16_t actionColor = focusTimerRunning ? COL_RED : COL_ACCENT;

  if (actionLabel) {
    tft.fillRoundRect(actionX, actionY - 4, actionW, 26, 8, COL_PANEL);
    tft.drawRoundRect(actionX, actionY - 4, actionW, 26, 8, actionColor);
    tft.setTextColor(actionColor, COL_PANEL);
    tft.drawCentreString(actionLabel, actionX + actionW / 2, actionY + 4, 2);
  } else {
    tft.setTextColor(COL_DIM, COL_PANEL_ALT);
    tft.drawCentreString("Tap outside to close", TIMER_MENU_X + TIMER_MENU_W / 2, TIMER_MENU_Y + TIMER_MENU_H - 13, 1);
  }
}

void drawAlertOverlay(bool force) {
  if (!alertDialogOpen) return;

  String countdown = alertCountdownText();
  bool flashOn = flashModeEnabled && ((millis() / 300UL) % 2UL == 0);
  setBacklight(flashModeEnabled ? (flashOn ? FLASH_BL_HIGH : FLASH_BL_LOW) : BL_FULL);
  String combined = String(alertTitle) + "|" + alertDetail + "|" + String(COL_PANEL_ALT) + "|" +
                    String(COL_ACCENT) + "|" + String(COL_TEXT);
  String flashKey = String(flashOn ? 1 : 0);
  if (force || textHash(combined) != cacheAlert || textHash(flashKey) != cacheAlertFlash) {
    cacheAlert = textHash(combined);
    cacheAlertFlash = textHash(flashKey);
    cacheAlertCountdown = 0;

    uint16_t backdrop = flashOn ? COL_ACCENT : COL_BG;
    uint16_t panelBorder = flashOn ? TFT_WHITE : COL_ACCENT;
    tft.fillRect(0, 0, SCREEN_W, SCREEN_H, backdrop);
    tft.fillRoundRect(ALERT_X, ALERT_Y, ALERT_W, ALERT_H, 12, COL_PANEL_ALT);
    tft.drawRoundRect(ALERT_X, ALERT_Y, ALERT_W, ALERT_H, 12, panelBorder);

    String detail = alertDetail;
    while (detail.length() > 1 && tft.textWidth(detail, 2) > ALERT_W - 20) detail.remove(detail.length() - 1);

    tft.setTextColor(COL_TEXT, COL_PANEL_ALT);
    tft.drawCentreString(alertTitle, ALERT_X + ALERT_W / 2, ALERT_Y + 14, 2);
    tft.setTextColor(COL_ACCENT, COL_PANEL_ALT);
    tft.drawCentreString(detail, ALERT_X + ALERT_W / 2, ALERT_Y + 42, 2);
    tft.setTextColor(COL_DIM, COL_PANEL_ALT);
    tft.drawCentreString("Tap anywhere to acknowledge", ALERT_X + ALERT_W / 2, ALERT_Y + 68, 1);
  }

  if (force || textHash(countdown) != cacheAlertCountdown) {
    cacheAlertCountdown = textHash(countdown);
    tft.fillRect(ALERT_X + 28, ALERT_Y + 82, ALERT_W - 56, 12, COL_PANEL_ALT);
    tft.setTextColor(COL_DIM, COL_PANEL_ALT);
    tft.drawCentreString(countdown.c_str(), ALERT_X + ALERT_W / 2, ALERT_Y + 82, 1);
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
  const int spacing = 12;
  int x = SCREEN_W / 2 - (count - 1) * spacing / 2;
  const int y = PAGE_ROW3_Y + HOME_WIDGET_H + 4;
  for (int i = 0; i < SCREEN_COUNT; i++) {
    if (i != 0 && !screenHasWidgets(i)) continue;
    if (i == currentScreen) tft.fillCircle(x, y, 2, COL_ACCENT);
    else tft.drawCircle(x, y, 2, COL_DIM);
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
  tft.fillScreen(COL_BG);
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
  tft.fillScreen(COL_BG);
  drawTopBar("Notes");
  drawNavBar();

  drawCard(8, 42, 224, 226, true);

  pageDirty = false;
  lastDrawnPage = PAGE_NOTES;
  lastNotesText = 0;
}

void updateNotesDynamic() {
  if (textHash(notesText) != lastNotesText || notesDirty) {
    tft.fillRect(18, 54, 204, 196, COL_PANEL);
    drawWrappedTextLimited(18, 54, 198, notesText, 2, COL_TEXT, COL_PANEL, 12);
    lastNotesText = textHash(notesText);
    notesDirty = false;
  }
}

void drawStatusPageFull() {
  tft.fillScreen(COL_BG);
  drawTopBar("Status");
  drawNavBar();

  drawCard(8, PAGE_ROW1_Y, 108, PAGE_WIDGET_H, true);
  drawCard(124, PAGE_ROW1_Y, 108, PAGE_WIDGET_H, true);
  drawCard(8, PAGE_ROW2_Y, 224, PAGE_WIDGET_H, true);
  drawCard(8, PAGE_ROW3_Y, 108, PAGE_WIDGET_H, true);
  drawCard(124, PAGE_ROW3_Y, 108, PAGE_WIDGET_H, true);

  pageDirty = false;
  lastDrawnPage = PAGE_STATUS;

  lastWifiText = 0;
  lastSignalText = 0;
  lastIpText = 0;
  lastUptimeText = 0;
  lastNetworkToggleText = 0;
}

void updateStatusDynamic() {
  String w = wifiStatusText();
  if (textHash(w) != lastWifiText) {
    tft.fillRect(18, PAGE_ROW1_Y + 24, 88, 30, COL_PANEL);
    tft.setTextColor(COL_DIM, COL_PANEL);
    tft.drawString("WiFi", 18, PAGE_ROW1_Y + 8, 2);
    tft.setTextColor(statusColor(), COL_PANEL);
    tft.drawString(w, 18, PAGE_ROW1_Y + 32, 2);
    lastWifiText = textHash(w);
  }

  String s = signalText();
  if (textHash(s) != lastSignalText) {
    tft.fillRect(134, PAGE_ROW1_Y + 30, 88, 24, COL_PANEL);
    tft.setTextColor(COL_DIM, COL_PANEL);
    tft.drawString("Signal", 134, PAGE_ROW1_Y + 8, 2);
    tft.setTextColor(COL_TEXT, COL_PANEL);
    tft.drawString(s, 134, PAGE_ROW1_Y + 30, 4);
    lastSignalText = textHash(s);
  }

  String ip = ipText();
  if (textHash(ip) != lastIpText) {
    tft.fillRect(18, PAGE_ROW2_Y + 30, 200, 18, COL_PANEL);
    tft.setTextColor(COL_DIM, COL_PANEL);
    tft.drawString("IP address", 18, PAGE_ROW2_Y + 8, 2);
    tft.setTextColor(COL_TEXT, COL_PANEL);
    tft.drawString(ip, 18, PAGE_ROW2_Y + 30, 2);
    lastIpText = textHash(ip);
  }

  String up = uptimeText();
  String upCombined = up + "|" + lastSyncText();
  if (textHash(upCombined) != lastUptimeText) {
    tft.fillRect(18, PAGE_ROW3_Y + 26, 88, 26, COL_PANEL);
    tft.setTextColor(COL_DIM, COL_PANEL);
    tft.drawString("Uptime", 18, PAGE_ROW3_Y + 10, 2);
    tft.setTextColor(COL_TEXT, COL_PANEL);
    tft.drawString(up, 18, PAGE_ROW3_Y + 26, 2);
    tft.setTextColor(COL_DIM, COL_PANEL);
    tft.drawString(lastSyncText(), 18, PAGE_ROW3_Y + 42, 1);
    lastUptimeText = textHash(upCombined);
  }

  String networkLabel = wifiEnabled ? "Enabled" : "Disabled";
  if (textHash(networkLabel) != lastNetworkToggleText) {
    uint16_t btnBg = wifiEnabled ? COL_ACCENT : COL_PANEL_ALT;
    uint16_t btnFg = wifiEnabled ? TFT_BLACK : COL_TEXT;
    uint16_t btnStroke = wifiEnabled ? COL_ACCENT : COL_STROKE;

    tft.fillRect(132, PAGE_ROW3_Y + 8, 92, 42, COL_PANEL);
    tft.setTextColor(COL_DIM, COL_PANEL);
    tft.drawString("Network", 134, PAGE_ROW3_Y + 10, 2);
    tft.fillRoundRect(134, PAGE_ROW3_Y + 30, 88, 22, 8, btnBg);
    tft.drawRoundRect(134, PAGE_ROW3_Y + 30, 88, 22, 8, btnStroke);
    tft.setTextColor(btnFg, btnBg);
    tft.drawCentreString(networkLabel.c_str(), 178, PAGE_ROW3_Y + 32, 2);
    lastNetworkToggleText = textHash(networkLabel);
  }
}

void drawCurrentPageFull() {
  if (currentPage == PAGE_ENERGY && !agileConfigured()) currentPage = PAGE_HOME;
  switch (currentPage) {
    case PAGE_HOME:    drawHomePageFull(); break;
    case PAGE_NOTES:   drawNotesPageFull(); break;
    case PAGE_STATUS:  drawStatusPageFull(); break;
    case PAGE_ENERGY:  drawEnergyPageFull(); break;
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
// The nav bar: Home, Notes and Status, plus Energy when Octopus Agile is set up.
int navPageCount() {
  return agileConfigured() ? 4 : 3;
}

Page navPageAt(int index) {
  const Page pages[NAV_MAX_BUTTONS] = {PAGE_HOME, PAGE_NOTES, PAGE_STATUS, PAGE_ENERGY};
  return pages[constrain(index, 0, navPageCount() - 1)];
}

const char* navPageName(Page page) {
  switch (page) {
    case PAGE_HOME:   return "Home";
    case PAGE_NOTES:  return "Notes";
    case PAGE_STATUS: return "Status";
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
  } else if (newPage != currentPage) {
    currentPage = newPage;
    lastScreenChangeMs = millis();
    pageDirty = true;
  }
}
