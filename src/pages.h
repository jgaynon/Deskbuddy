// Pages (Home, Weather, Notes, Status), overlays, touch handling and navigation.
#pragma once

void drawFocusMenuOverlay(bool force = false);
void drawTimerDoneOverlay(bool force = false);
void drawHomePageFull();
void updateHomeDynamic();
void drawWeatherPageFull();
void updateWeatherDynamic();
void drawNotesPageFull();
void updateNotesDynamic();
void drawStatusPageFull();
void updateStatusDynamic();
void drawCurrentPageFull();
void updateCurrentPageDynamic();
bool handleFocusMenuTouch(int x, int y);
bool handleHomeTouch(int x, int y);
bool handleTimerDoneDialogTouch(int x, int y);
bool handleStatusTouch(int x, int y);
void handleNavTouch(int x, int y);
