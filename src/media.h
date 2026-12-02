// Now playing: what the PC is playing (Spotify first), pushed by the PC script
// from the Windows media session, and the Music page that shows it with
// previous / play-pause / next buttons. The buttons go back to the PC as the
// reply to its next push.
#pragma once

constexpr int MEDIA_ART_SIZE = 80;                      // album art, square, RGB565
constexpr unsigned long MEDIA_FRESH_MS = 60UL * 1000UL;  // the Music button shows while pushes keep coming
constexpr unsigned long MEDIA_ART_KEEP_MS = 15UL * 60UL * 1000UL;  // then the art is forgotten
constexpr int MEDIA_POLL_FAST_MS = 400;     // how often the PC pushes while the Music page shows...
constexpr int MEDIA_POLL_SLOW_MS = 10000;   // ...and otherwise (it also pushes whenever the track changes)

void drawUsageBarOn(TFT_eSPI& g, int x, int y, int w, int h, float percent, uint16_t color);
bool mediaFresh();             // something to show (the Music nav button)
void mediaHousekeeping();      // from loop(): forgets the art after a long silence
void handleMediaPost();        // POST /api/media (JSON)
void handleMediaArtDone();     // POST /api/media/art?id=N (multipart upload of the raw art)
void handleMediaArtUpload();

void drawMusicPageFull();
void updateMusicDynamic();
bool handleMusicTouch(int x, int y);
