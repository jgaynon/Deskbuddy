// Focus timer state machine.
#pragma once

int sanitizeTimerMinutes(int value);
void resetFocusTimer();
void startFocusTimer(unsigned long minutes);
void dismissTimerDoneDialog();
void openTimerDoneDialog();
void updateFocusTimerState();
void updateTimerDoneDialogState();
