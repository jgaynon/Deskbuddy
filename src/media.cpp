// Now playing (see media.h). The web handlers and the drawing both run on the
// UI task (WebServer is polled from loop()), so no locking is needed.
#include "app.h"

namespace {

struct MediaStatus {
  bool hasData;
  char app[16];       // "Spotify", "Chrome"...
  char title[72];
  char artist[56];
  char album[56];
  bool playing;
  uint32_t posSec;    // at receivedMs
  uint32_t durSec;    // 0 = unknown
  unsigned long receivedMs;
  uint32_t artId;     // the art the PC has for this track; 0 = none
};

MediaStatus media = {};
uint32_t trackVersion = 0;  // goes up when the track (or app) changes

// The album art, native byte order. It lives in spare instruction memory, which
// nothing else can use: it only allows reads and writes of whole 32-bit words,
// so it is filled and drawn through the two helpers below.
constexpr size_t ART_BYTES = MEDIA_ART_SIZE * MEDIA_ART_SIZE * 2;
uint32_t* art = nullptr;
uint32_t artIdLoaded = 0;   // which art `art` holds; 0 = none
size_t artReceived = 0;
uint32_t artUploadId = 0;
bool artUploadAuthorized = false;

char pendingCmd[8] = "";    // "prev", "toggle" or "next", sent with the next reply

// After a tap the page shows the result at once; for a moment the PC can still
// report the old state (the player hasn't reacted yet), which is ignored.
constexpr unsigned long OPTIMISTIC_MS = 2500;
unsigned long optimisticUntil = 0;
bool optimisticPlaying = false;

// The pressed button lights up briefly.
constexpr unsigned long PRESS_MS = 250;
int pressedButton = -1;     // 0 prev, 1 play/pause, 2 next
unsigned long pressedUntil = 0;
int drawnPressed = -1;

bool authorized() {
  if (devicePassword.length() > 0 && !server.authenticate(OTA_USER, devicePassword.c_str())) {
    server.requestAuthentication(BASIC_AUTH, "Ghostlight", "Device password required");
    return false;
  }
  return true;
}

uint32_t positionNow() {
  uint32_t pos = media.posSec;
  if (media.playing) pos += (millis() - media.receivedMs) / 1000UL;
  if (media.durSec && pos > media.durSec) pos = media.durSec;
  return pos;
}

String minSec(uint32_t s) {
  char buf[12];
  snprintf(buf, sizeof(buf), "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  return String(buf);
}

// ---------------------------------------------------------------- layout
constexpr int CARD_Y = PAGE_ROW1_Y;   // the track card
constexpr int CARD_H = 140;
constexpr int ART_X = 18, ART_Y = CARD_Y + 10;
constexpr int TEXT_X = ART_X + MEDIA_ART_SIZE + 10;
constexpr int TEXT_W = 232 - 10 - TEXT_X;
constexpr int BAR_Y = ART_Y + MEDIA_ART_SIZE + 12;
constexpr int CTRL_Y = CARD_Y + CARD_H + 8;  // the buttons card
constexpr int CTRL_H = SCREEN_H - NAV_H - 8 - CTRL_Y;

uint32_t drawnTrack = 0;
bool drawnPlaying = false;
bool drawnFresh = false;
uint32_t drawnArt = 0;
uint32_t drawnSecond = 0;

bool allocateArt() {
  if (!art) art = (uint32_t*)heap_caps_malloc(ART_BYTES, MALLOC_CAP_32BIT | MALLOC_CAP_EXEC);
  return art;
}

void writeArt(size_t at, const uint8_t* data, size_t count) {
  for (size_t i = 0; i < count; i++, at++) {
    int shift = (at % 4) * 8;
    art[at / 4] = (art[at / 4] & ~(0xFFUL << shift)) | ((uint32_t)data[i] << shift);
  }
}

void readArtRow(int row, uint32_t* out) {
  constexpr int WORDS = MEDIA_ART_SIZE / 2;  // two pixels each
  for (int i = 0; i < WORDS; i++) out[i] = art[row * WORDS + i];
}

// Draws the art from RAM, or a record as a stand-in.
void drawArt() {
  if (artIdLoaded && artIdLoaded == media.artId) {
    uint32_t words[MEDIA_ART_SIZE / 2];
    uint16_t* pixels = reinterpret_cast<uint16_t*>(words);
    for (int row = 0; row < MEDIA_ART_SIZE; row++) {
      readArtRow(row, words);
      if (gfx == &tft) {
        tft.pushImage(ART_X, ART_Y + row, MEDIA_ART_SIZE, 1, pixels);  // tft swaps bytes (setSwapBytes(true) at start)
      } else {
        // pushImage isn't virtual: a screenshot strip must be called as a sprite.
        TFT_eSprite* spr = static_cast<TFT_eSprite*>(gfx);
        spr->setSwapBytes(true);
        spr->pushImage(ART_X, ART_Y + row, MEDIA_ART_SIZE, 1, pixels);
        spr->setSwapBytes(false);
      }
    }
    return;
  }
  const int cx = ART_X + MEDIA_ART_SIZE / 2, cy = ART_Y + MEDIA_ART_SIZE / 2;
  gfx->fillRect(ART_X, ART_Y, MEDIA_ART_SIZE, MEDIA_ART_SIZE, COL_PANEL_ALT);
  gfx->fillCircle(cx, cy, 30, tint(COL_STROKE, COL_PANEL_ALT, 160));
  for (int r = 26; r > 12; r -= 5) gfx->drawCircle(cx, cy, r, COL_PANEL_ALT);
  gfx->fillCircle(cx, cy, 8, COL_ACCENT);
  gfx->fillCircle(cx, cy, 2, COL_PANEL_ALT);
}

// Up to maxLines lines of text wrapped at spaces; the last one is shortened if
// the text goes on. Returns the y below the last line.
int drawWrapped(const String& text, int x, int y, int maxW, int maxLines, uint8_t size, int lineH) {
  String rest = text;
  rest.trim();
  for (int line = 0; line < maxLines && rest.length(); line++) {
    String out = rest;
    if (measureText(*gfx, out, size) > maxW) {
      // Longest prefix ending at a space that fits.
      int cut = -1;
      for (int i = 1; i < (int)rest.length(); i++) {
        if (rest[i] == ' ' && measureText(*gfx, rest.substring(0, i), size) <= maxW) cut = i;
      }
      out = cut > 0 ? rest.substring(0, cut) : rest;
    }
    if (line == maxLines - 1 && out.length() < rest.length()) out = rest;  // last line: cut with ".."
    drawText(*gfx, fitText(*gfx, out, size, maxW), x, y, size);
    rest = rest.substring(out.length());
    rest.trim();
    y += lineH;
  }
  return y;
}

void drawProgress() {
  const int x = ART_X, w = 232 - 10 - ART_X;
  gfx->fillRect(x, BAR_Y - 2, w, 30, COL_PANEL);
  uint32_t pos = positionNow();
  float pct = media.durSec ? 100.0f * pos / media.durSec : -1;
  drawUsageBarOn(*gfx, x, BAR_Y, w, CARD_BAR_H, pct, COL_ACCENT);
  if (media.durSec) {  // no length (Spotify read from its window title): no times either
    gfx->setTextColor(COL_DIM, COL_PANEL);
    gfx->setTextDatum(TL_DATUM);
    drawText(*gfx, minSec(pos), x, BAR_Y + 8, TEXT_CAPTION);
    gfx->setTextDatum(TR_DATUM);
    drawText(*gfx, minSec(media.durSec), x + w, BAR_Y + 8, TEXT_CAPTION);
    gfx->setTextDatum(TL_DATUM);
  }
}

void drawTrackCard() {
  drawCard(8, CARD_Y, 224, CARD_H);
  gfx->setTextDatum(TL_DATUM);
  if (!mediaFresh()) {
    drawArt();
    gfx->setTextColor(COL_TEXT, COL_PANEL);
    drawText(*gfx, "Nothing playing", TEXT_X, ART_Y + 4, TEXT_BODY);
    gfx->setTextColor(COL_DIM, COL_PANEL);
    drawWrapped("Play something in Spotify on your PC (with the Ghostlight script running).", TEXT_X,
                ART_Y + 26, TEXT_W, 4, TEXT_CAPTION, 15);
    return;
  }
  drawArt();
  // App name and state, then title, artist and album.
  String app = media.app;
  app.toUpperCase();
  gfx->setTextColor(COL_ACCENT, COL_PANEL);
  drawText(*gfx, fitText(*gfx, app, TEXT_CAPTION, TEXT_W - 50), TEXT_X, ART_Y, TEXT_CAPTION);
  gfx->setTextDatum(TR_DATUM);
  gfx->setTextColor(COL_DIM, COL_PANEL);
  drawText(*gfx, media.playing ? "PLAYING" : "PAUSED", 222, ART_Y, TEXT_CAPTION);
  gfx->setTextDatum(TL_DATUM);
  gfx->setTextColor(COL_TEXT, COL_PANEL);
  int y = drawWrapped(media.title, TEXT_X, ART_Y + 16, TEXT_W, 2, TEXT_BODY, 17);
  gfx->setTextColor(COL_DIM, COL_PANEL);
  if (media.artist[0]) {
    drawText(*gfx, fitText(*gfx, media.artist, TEXT_CAPTION, TEXT_W), TEXT_X, y + 2, TEXT_CAPTION);
    y += 15;
  }
  if (media.album[0] && y + 15 <= ART_Y + MEDIA_ART_SIZE) {
    drawText(*gfx, fitText(*gfx, media.album, TEXT_CAPTION, TEXT_W), TEXT_X, y + 2, TEXT_CAPTION);
  }
  drawProgress();
}

// Previous, play/pause and next as three buttons; play/pause filled with the accent.
void drawControls() {
  drawCard(8, CTRL_Y, 224, CTRL_H);
  const int cy = CTRL_Y + CTRL_H / 2;
  const bool fresh = mediaFresh();
  uint16_t icon = fresh ? COL_TEXT : COL_STROKE;
  // A tinted pill behind the button just pressed.
  if (pressedButton >= 0 && millis() < pressedUntil) {
    const int centres[3] = {52, 120, 188};
    gfx->fillRoundRect(centres[pressedButton] - 30, cy - 26, 60, 52, 14, tint(COL_ACCENT, COL_PANEL, 70));
  }
  // previous: bar + triangle
  int px = 52;
  gfx->fillRect(px - 10, cy - 8, 3, 16, icon);
  gfx->fillTriangle(px + 8, cy - 8, px + 8, cy + 8, px - 6, cy, icon);
  // next
  int nx = 188;
  gfx->fillRect(nx + 7, cy - 8, 3, 16, icon);
  gfx->fillTriangle(nx - 8, cy - 8, nx - 8, cy + 8, nx + 6, cy, icon);
  // play/pause
  const int r = 22;
  gfx->fillCircle(120, cy, r, fresh ? COL_ACCENT : COL_PANEL_ALT);
  uint16_t fg = fresh ? COL_BG : COL_STROKE;
  if (fresh && media.playing) {
    gfx->fillRect(120 - 8, cy - 9, 5, 18, fg);
    gfx->fillRect(120 + 3, cy - 9, 5, 18, fg);
  } else {
    gfx->fillTriangle(120 - 6, cy - 10, 120 - 6, cy + 10, 120 + 11, cy, fg);
  }
}

}  // namespace

// The bar in the usage style, on any target (the screen or a screenshot strip).
void drawUsageBarOn(TFT_eSPI& g, int x, int y, int w, int h, float percent, uint16_t color) {
  int r = h / 2;
  g.fillRoundRect(x, y, w, h, r, tint(COL_STROKE, COL_PANEL, 150));
  if (percent < 0) return;
  int fillW = (int)lroundf(w * constrain(percent, 0.0f, 100.0f) / 100.0f);
  if (fillW > 0) g.fillRoundRect(x, y, max(fillW, h), h, r, color);
}

bool mediaFresh() {
  return media.hasData && media.title[0] && millis() - media.receivedMs < MEDIA_FRESH_MS;
}

void mediaHousekeeping() {
  // After a long silence the next track starts without stale art.
  if (artIdLoaded && millis() - media.receivedMs > MEDIA_ART_KEEP_MS) artIdLoaded = 0;
}

void handleMediaPost() {
  if (!authorized()) return;
  JsonDocument doc;
  if (!server.hasArg("plain") || deserializeJson(doc, server.arg("plain")) || !doc.is<JsonObject>()) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"invalid JSON\"}");
    return;
  }
  MediaStatus next = {};
  strlcpy(next.app, doc["app"] | "", sizeof(next.app));
  strlcpy(next.title, doc["title"] | "", sizeof(next.title));
  strlcpy(next.artist, doc["artist"] | "", sizeof(next.artist));
  strlcpy(next.album, doc["album"] | "", sizeof(next.album));
  next.playing = doc["playing"] | false;
  next.posSec = doc["pos"] | 0u;
  next.durSec = doc["dur"] | 0u;
  next.artId = doc["art_id"] | 0u;
  next.receivedMs = millis();
  next.hasData = true;
  bool newTrack = strcmp(next.title, media.title) || strcmp(next.artist, media.artist) || strcmp(next.app, media.app);
  if (newTrack) trackVersion++;
  if (millis() < optimisticUntil && !newTrack) {
    if (next.playing == optimisticPlaying) optimisticUntil = 0;  // the player caught up
    else next.playing = optimisticPlaying;
  }
  media = next;

  JsonDocument reply;
  reply["ok"] = true;
  reply["art"] = media.artId != 0 && media.artId != artIdLoaded;  // please send the art
  if (pendingCmd[0]) reply["cmd"] = pendingCmd;
  pendingCmd[0] = 0;
  // How soon to push again: quickly while the Music page is on screen, so the
  // buttons answer fast; otherwise only now and then.
  bool watching = currentPage == PAGE_MUSIC && !sleepOff && !screensaverActive;
  reply["poll_ms"] = watching ? MEDIA_POLL_FAST_MS : MEDIA_POLL_SLOW_MS;
  String out;
  serializeJson(reply, out);
  server.send(200, "application/json", out);
}

// The art arrives as a file upload (raw RGB565, MEDIA_ART_SIZE^2 pixels),
// written straight into the buffer, so it never sits in memory twice.
void handleMediaArtUpload() {
  HTTPUpload& upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    artUploadAuthorized = devicePassword.length() == 0 || server.authenticate(OTA_USER, devicePassword.c_str());
    artReceived = 0;
    artUploadId = strtoul(server.arg("id").c_str(), nullptr, 10);
    artIdLoaded = 0;  // half-written until the end
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!artUploadAuthorized || !allocateArt()) return;
    size_t n = min(upload.currentSize, ART_BYTES - artReceived);
    writeArt(artReceived, upload.buf, n);
    artReceived += n;
  } else if (upload.status == UPLOAD_FILE_END) {
    if (artUploadAuthorized && artReceived == ART_BYTES) artIdLoaded = artUploadId;
  }
}

void handleMediaArtDone() {
  if (!artUploadAuthorized) {
    authorized();  // sends the login prompt
    return;
  }
  bool ok = artIdLoaded != 0;
  server.send(ok ? 200 : 400, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

void drawMusicPageFull() {
  drawBackground();
  drawTopBar("Music");
  drawNavBar();
  drawTrackCard();
  drawControls();
  drawnTrack = trackVersion;
  drawnPlaying = media.playing;
  drawnFresh = mediaFresh();
  drawnArt = artIdLoaded;
  drawnSecond = positionNow();
  pageDirty = false;
  lastDrawnPage = PAGE_MUSIC;
}

// Redraws the card when the track, art or state changed, otherwise just the
// progress bar once a second while playing.
void updateMusicDynamic() {
  bool fresh = mediaFresh();
  int pressed = millis() < pressedUntil ? pressedButton : -1;
  if (trackVersion != drawnTrack || fresh != drawnFresh || artIdLoaded != drawnArt || media.playing != drawnPlaying) {
    drawnPressed = pressed;
    drawTrackCard();
    drawControls();
    drawnTrack = trackVersion;
    drawnFresh = fresh;
    drawnArt = artIdLoaded;
    drawnPlaying = media.playing;
    drawnSecond = positionNow();
    return;
  }
  if (pressed != drawnPressed) {
    drawnPressed = pressed;
    drawControls();
  }
  if (fresh && media.playing && positionNow() != drawnSecond) {
    drawnSecond = positionNow();
    drawProgress();
  }
}

bool handleMusicTouch(int x, int y) {
  if (currentPage != PAGE_MUSIC || y < CTRL_Y || y >= CTRL_Y + CTRL_H || !mediaFresh()) return false;
  pressedButton = x < 80 ? 0 : x < 160 ? 1 : 2;
  pressedUntil = millis() + PRESS_MS;
  const char* cmds[3] = {"prev", "toggle", "next"};
  strlcpy(pendingCmd, cmds[pressedButton], sizeof(pendingCmd));
  // Show the result at once; the PC's pushes confirm it.
  if (pressedButton == 1) {
    media.posSec = positionNow();
    media.playing = !media.playing;
    optimisticPlaying = media.playing;
    optimisticUntil = millis() + OPTIMISTIC_MS;
  } else {
    media.posSec = 0;  // a new track (or the start of this one)
  }
  media.receivedMs = millis();
  updateMusicDynamic();
  return true;
}
