// Backlight and auto sleep.
#pragma once

void setBacklight(int value);
void wakeDisplay(bool clearManualMode = true);
void enterSleepDim();
void enterSleepOff();
void toggleSleepMode();
void handleAutoSleep();
