// Pages (widget screens, Notes, Status), pop-ups, touch handling and navigation.
#pragma once

void drawFocusMenuOverlay(bool force = false);
void drawAlertOverlay(bool force = false);
int activeScreenCount();
void drawScreenDots();
void nextScreen();
void updateScreenRotation();
void drawHomePageFull();
void updateHomeDynamic();
void drawNotesPageFull();
void updateNotesDynamic();
void drawStatusPageFull();
void updateStatusDynamic();
void drawCurrentPageFull();
void updateCurrentPageDynamic();
bool handleFocusMenuTouch(int x, int y);
bool handleHomeTouch(int x, int y);
bool handleAlertTouch(int x, int y);
bool handleStatusTouch(int x, int y);
void handleNavTouch(int x, int y);
int navPageCount();
Page navPageAt(int index);
const char* navPageName(Page page);
bool navPageActive(Page page);  // the current page, or Status while the event log shows

// energy_page.cpp
void drawEnergyPageFull();
void updateEnergyDynamic();
void drawEnergyPreview(int part, bool demo);
