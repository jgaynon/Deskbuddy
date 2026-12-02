// Screensaver: hex "digital rain" in the accent colour after a while without
// a touch (the Screensaver setting). A tap goes back; a pop-up stops it too.
#pragma once

extern bool screensaverActive;
extern int screensaverMin;  // 0 = off

void maybeStartScreensaver();  // from loop(): starts it once the screen has been idle long enough
void screensaverFrame();       // from loop() while active: draws the next frame when it's due
void screensaverStop();        // the page is redrawn on the next loop
void screensaverPreview();     // a still frame, for /api/screen?overlay=rain
