// Moon phase, computed on the device (no network needed).
#include "app.h"

namespace {
constexpr double SYNODIC_MONTH_DAYS = 29.530588853;
constexpr double KNOWN_NEW_MOON_UTC = 947182440.0;  // 2000-01-06 18:14 UTC
}

// Mean-phase approximation: accurate to within about half a day, which is
// plenty for a phase picture and a "% lit" figure.
MoonInfo moonInfoAt(time_t t) {
  double days = ((double)t - KNOWN_NEW_MOON_UTC) / 86400.0;
  double age = fmod(days, SYNODIC_MONTH_DAYS);
  if (age < 0) age += SYNODIC_MONTH_DAYS;

  double phase = age / SYNODIC_MONTH_DAYS;  // 0 = new, 0.5 = full
  MoonInfo info;
  info.ageDays = (float)age;
  info.illumination = (float)((1.0 - cos(2.0 * M_PI * phase)) / 2.0);
  info.phaseIndex = (int)floor(phase * 8.0 + 0.5) % 8;
  return info;
}

const char* moonPhaseName(int phaseIndex) {
  static const char* const names[8] = {
    "New moon", "Waxing crescent", "First quarter", "Waxing gibbous",
    "Full moon", "Waning gibbous", "Last quarter", "Waning crescent"
  };
  return names[((phaseIndex % 8) + 8) % 8];
}

// Draws the disc row by row: the lit part runs from the terminator to the limb.
// Seen from the northern hemisphere a waxing moon is lit on the right; from the
// southern hemisphere it is mirrored.
void drawMoonPhase(TFT_eSprite& spr, int cx, int cy, int r, float ageDays, bool southern,
                   uint16_t litColor, uint16_t darkColor) {
  float phase = ageDays / (float)SYNODIC_MONTH_DAYS;
  float k = cosf(2.0f * (float)M_PI * phase);  // 1 at new moon, -1 at full
  bool waxing = phase < 0.5f;

  spr.fillCircle(cx, cy, r, darkColor);
  for (int dy = -r; dy <= r; dy++) {
    float half = sqrtf((float)(r * r - dy * dy));
    float x0 = waxing ? half * k : -half;
    float x1 = waxing ? half : -half * k;
    if (southern) {
      float a = -x1;
      x1 = -x0;
      x0 = a;
    }
    int xs = (int)lroundf(x0);
    int xe = (int)lroundf(x1);
    if (xe > xs) spr.drawFastHLine(cx + xs, cy + dy, xe - xs, litColor);
  }
}
