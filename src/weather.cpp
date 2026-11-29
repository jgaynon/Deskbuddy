// Weather, sunrise/sunset (Open-Meteo) and the Kp index (NOAA SWPC).
#include "app.h"

namespace {

// Downloads url and parses the JSON straight from the connection, so the
// response body is never copied into a String first.
bool getJson(const char* url, JsonDocument& doc) {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure client;
  client.setInsecure();  // public, read-only data; the device has no certificate store

  HTTPClient http;
  http.useHTTP10(true);  // HTTP/1.0 means no chunked encoding, so the stream is plain JSON
  http.setTimeout(8000);
  if (!http.begin(client, url)) return false;

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("GET %s -> HTTP %d\n", url, code);
    http.end();
    return false;
  }

  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  if (err) {
    Serial.printf("GET %s -> bad JSON: %s\n", url, err.c_str());
    return false;
  }
  return true;
}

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
  char url[420];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,wind_speed_10m,wind_direction_10m,uv_index"
           "&hourly=precipitation&forecast_hours=1"
           "&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset"
           "&forecast_days=1&timezone=auto&timeformat=unixtime&wind_speed_unit=ms",
           LAT, LNG);

  JsonDocument doc;
  if (!getJson(url, doc)) return false;

  JsonObjectConst current = doc["current"];
  JsonObjectConst daily = doc["daily"];
  if (current.isNull() || daily.isNull()) return false;

  tempC = current["temperature_2m"] | NAN;
  windSpeedMs = current["wind_speed_10m"] | NAN;
  windDirectionDeg = current["wind_direction_10m"] | NAN;
  uvIndex = current["uv_index"] | NAN;
  tempMaxC = daily["temperature_2m_max"][0] | NAN;
  tempMinC = daily["temperature_2m_min"][0] | NAN;
  precipMm = doc["hourly"]["precipitation"][0] | NAN;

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
  if ((missing || (nowT - lastWeatherFetch) > (time_t)WEATHER_INTERVAL_SEC) &&
      WiFi.status() == WL_CONNECTED) {
    if (fetchWeather()) dataDirty = true;
  }
}

bool fetchKpIndex() {
  JsonDocument doc;
  if (!getJson("https://services.swpc.noaa.gov/products/noaa-planetary-k-index.json", doc)) return false;

  float kp;
  if (!parseKpFeed(doc.as<JsonVariantConst>(), kp)) {
    Serial.println("Kp feed: no usable value (format changed?)");
    return false;
  }
  kpIndex = kp;
  lastKpFetch = time(nullptr);
  lastSyncTime = lastKpFetch;
  return true;
}

void ensureKpIndex() {
  time_t nowT = time(nullptr);
  if ((isnan(kpIndex) || (nowT - lastKpFetch) > (time_t)KP_INTERVAL_SEC) &&
      WiFi.status() == WL_CONNECTED) {
    if (fetchKpIndex()) dataDirty = true;
  }
}
