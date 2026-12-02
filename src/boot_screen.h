// The start-up screen: a log of the boot steps and the services coming online.
#pragma once

enum BootState : uint8_t { BOOT_WAIT, BOOT_OK, BOOT_FAIL, BOOT_OFF };

void bootScreenBegin();                // clears the screen and draws the header
int bootStep(const char* name);        // adds a step shown as waiting; returns its index
void bootStepDone(int index, BootState state, const String& detail = "");
void bootScreenRedraw();               // after something else drew over it (the WiFi setup portal)
void bootWaitForServices(unsigned long maxWaitMs);
void bootScreenPreview();              // with sample progress, for /api/screen?overlay=boot
