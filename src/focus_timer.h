// Focus timer state machine.
#pragma once

int sanitizeTimerMinutes(int value);
void resetFocusTimer();
void startFocusTimer(unsigned long minutes);
void dismissAlertDialog();
void openAlertDialog(const char* title, const char* detail);
void openTimerDoneDialog();
void updateFocusTimerState();
void updateAlertDialogState();
