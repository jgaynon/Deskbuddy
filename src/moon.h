// Moon phase, computed on the device (no network needed).
#pragma once

struct MoonInfo {
  float ageDays;       // days since the last new moon, 0 .. 29.53
  float illumination;  // lit fraction of the disc, 0 .. 1
  int phaseIndex;      // 0 new, 1 waxing crescent, 2 first quarter, 3 waxing gibbous,
                       // 4 full, 5 waning gibbous, 6 last quarter, 7 waning crescent
};

MoonInfo moonInfoAt(time_t t);
const char* moonPhaseName(int phaseIndex);
void drawMoonPhase(TFT_eSprite& spr, int cx, int cy, int r, float ageDays, bool southern,
                   uint16_t litColor, uint16_t darkColor);
