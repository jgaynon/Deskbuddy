// Weather, sunrise/sunset (Open-Meteo) and the Kp index (NOAA SWPC).
#include "app.h"

namespace {

// Reads a Kp value from one entry of the NOAA feed: either an object such as
// {"time_tag":"...","Kp":2.33} or a row such as ["2024-05-10 00:00","2.33",...].
bool kpFromEntry(JsonVariantConst entry, float& out) {
  JsonVariantConst value;
  if (entry.is<JsonObjectConst>()) {
    for (const char* key : {"Kp", "kp_index", "kp", "estimated_kp"}) {
      value = entry[key];
      if (!value.isNull()) break;
    }
  } else if (entry.is<JsonArrayConst>()) {
    value = entry[1];
  }
  if (value.isNull()) return false;

  float kp;
  if (value.is<const char*>()) {
    const char* text = value.as<const char*>();
    char* end = nullptr;
    kp = strtof(text, &end);
    if (end == text) return false;  // not a number, e.g. the "Kp" header row
  } else if (value.is<float>()) {
    kp = value.as<float>();
  } else {
    return false;
  }
  if (!(kp >= 0.0f && kp <= 9.0f)) return false;
  out = kp;
  return true;
}

}  // namespace

// The feed has been published both as an array of objects and, earlier, as an
// array of string rows with a header row. Accept either and use the newest
// valid entry. Returns false (and leaves kpOut alone) if nothing usable is found.
bool parseKpFeed(JsonVariantConst feed, float& kpOut) {
  JsonArrayConst rows = feed.as<JsonArrayConst>();
  if (rows.isNull()) return false;
  for (int i = (int)rows.size() - 1; i >= 0; i--) {
    if (kpFromEntry(rows[i], kpOut)) return true;
  }
  return false;
}

bool fetchWeather() {
  // One request covers current conditions, this hour's rain, today's range and
  // today's sunrise/sunset. Times come back as Unix timestamps and are shown in
  // the device's own time zone.
  char url[512];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,wind_speed_10m,wind_direction_10m,uv_index"
           "&hourly=temperature_2m,precipitation,wind_speed_10m,uv_index&past_hours=24&forecast_hours=12"
           "&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset"
           "&forecast_days=1&timezone=auto&timeformat=unixtime&wind_speed_unit=ms",
           LAT, LNG);

  JsonDocument doc;
  if (httpGetJson(url, doc) != HTTP_CODE_OK) return false;

  JsonObjectConst current = doc["current"];
  JsonObjectConst daily = doc["daily"];
  if (current.isNull() || daily.isNull()) return false;

  tempC = current["temperature_2m"] | NAN;
  windSpeedMs = current["wind_speed_10m"] | NAN;
  windDirectionDeg = current["wind_direction_10m"] | NAN;
  uvIndex = current["uv_index"] | NAN;
  tempMaxC = daily["temperature_2m_max"][0] | NAN;
  tempMinC = daily["temperature_2m_min"][0] | NAN;

  // Hourly values for the graphs; the current hour also gives this hour's rain.
  JsonObjectConst hourly = doc["hourly"];
  JsonArrayConst times = hourly["time"];
  WeatherHistory hist = {};
  hist.nowIndex = -1;
  time_t nowT = time(nullptr);
  hist.count = min((int)times.size(), WEATHER_HOURS);
  for (int i = 0; i < hist.count; i++) {
    hist.temp[i] = hourly["temperature_2m"][i] | NAN;
    hist.rain[i] = hourly["precipitation"][i] | NAN;
    hist.wind[i] = hourly["wind_speed_10m"][i] | NAN;
    hist.uv[i] = hourly["uv_index"][i] | NAN;
    if (times[i].as<int64_t>() <= (int64_t)nowT) hist.nowIndex = i;
  }
  precipMm = hist.nowIndex >= 0 ? hist.rain[hist.nowIndex] : NAN;
  lockData();
  weatherHistory = hist;
  unlockData();

  time_t sunrise = daily["sunrise"][0].as<int64_t>();
  time_t sunset = daily["sunset"][0].as<int64_t>();
  sunriseMin = sunrise > 0 ? minutesFromLocalEpoch(sunrise) : -1;
  sunsetMin = sunset > 0 ? minutesFromLocalEpoch(sunset) : -1;

  lastWeatherFetch = time(nullptr);
  lastSyncTime = lastWeatherFetch;
  return true;
}

void ensureWeather() {
  time_t nowT = time(nullptr);
  bool missing = isnan(tempC) || isnan(tempMinC) || isnan(tempMaxC) || isnan(precipMm) ||
                 isnan(windSpeedMs) || isnan(windDirectionDeg) || isnan(uvIndex) ||
                 sunriseMin < 0 || sunsetMin < 0;
  static time_t retryAt = 0;
  if ((missing || (nowT - lastWeatherFetch) > (time_t)WEATHER_INTERVAL_SEC) && nowT >= retryAt &&
      WiFi.status() == WL_CONNECTED) {
    if (fetchWeather()) dataDirty = true;
    else retryAt = nowT + FETCH_RETRY_SEC;
  }
}

bool fetchKpIndex() {
  JsonDocument doc;
  if (httpGetJson("https://services.swpc.noaa.gov/products/noaa-planetary-k-index.json", doc) != HTTP_CODE_OK) {
    return false;
  }

  float kp;
  if (!parseKpFeed(doc.as<JsonVariantConst>(), kp)) {
    Serial.println("Kp feed: no usable value (format changed?)");
    return false;
  }
  kpIndex = kp;

  // The last 48 hours (16 three-hour values), oldest first.
  float recent[KP_HISTORY];
  int found = 0;
  JsonArrayConst rows = doc.as<JsonArrayConst>();
  for (int i = (int)rows.size() - 1; i >= 0 && found < KP_HISTORY; i--) {
    float v;
    if (kpFromEntry(rows[i], v)) recent[found++] = v;
  }
  lockData();
  kpHistoryCount = found;
  for (int i = 0; i < found; i++) kpHistory[i] = recent[found - 1 - i];
  unlockData();

  lastKpFetch = time(nullptr);
  lastSyncTime = lastKpFetch;
  return true;
}

void ensureKpIndex() {
  time_t nowT = time(nullptr);
  static time_t retryAt = 0;
  if ((isnan(kpIndex) || (nowT - lastKpFetch) > (time_t)KP_INTERVAL_SEC) && nowT >= retryAt &&
      WiFi.status() == WL_CONNECTED) {
    if (fetchKpIndex()) dataDirty = true;
    else retryAt = nowT + FETCH_RETRY_SEC;
  }
}
