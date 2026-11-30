// Octopus Agile prices: half-hourly unit rates for the next day or so, from
//   https://api.octopus.energy/v1/products/<product>/electricity-tariffs/
//     E-1R-<product>-<region>/standard-unit-rates/
// Tomorrow's prices are published around 4 pm. Runs in the fetch task.
#include "app.h"

namespace {

AgileStatus status = {};  // guarded by dataMutex
volatile bool refreshRequested = true;
time_t lastFetch = 0;

// "2026-11-30T22:30:00Z" -> Unix time.
time_t utcFromIso(const char* text) {
  int y, mo, d, h, mi, s = 0;
  if (sscanf(text, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) < 5) return 0;
  // Days from 1970-01-01 (Howard Hinnant's days_from_civil).
  y -= mo <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  int yoe = y - era * 400;
  int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  long days = (long)era * 146097 + doe - 719468;
  return (time_t)days * 86400 + h * 3600 + mi * 60 + s;
}

void isoFromUtc(time_t t, char* out, size_t size) {
  struct tm tmUtc;
  gmtime_r(&t, &tmUtc);
  strftime(out, size, "%Y-%m-%dT%H:%MZ", &tmUtc);
}

void storeProblem(const char* text) {
  lockData();
  status.ok = false;
  strlcpy(status.problem, text, sizeof(status.problem));
  unlockData();
}

bool fetchPrices(const IntegrationConfig& cfg) {
  const char* product = cfg.agileProduct[0] ? cfg.agileProduct : AGILE_DEFAULT_PRODUCT;
  time_t now = time(nullptr);
  char from[24], to[24];
  isoFromUtc(now - 30 * 60, from, sizeof(from));
  isoFromUtc(now + 48 * 3600, to, sizeof(to));
  char url[256];
  snprintf(url, sizeof(url),
           "https://api.octopus.energy/v1/products/%s/electricity-tariffs/E-1R-%s-%c/standard-unit-rates/"
           "?page_size=100&period_from=%s&period_to=%s",
           product, product, cfg.agileRegion[0], from, to);

  JsonDocument filter;
  JsonObject f = filter["results"][0].to<JsonObject>();
  f["value_inc_vat"] = true;
  f["valid_from"] = true;
  f["payment_method"] = true;
  JsonDocument doc;
  int code = httpGetJson(url, doc, nullptr, &filter);
  if (code != HTTP_CODE_OK) {
    storeProblem(code == 404 ? "Tariff not found" : code < 0 ? "Can't reach Octopus" : "Octopus error");
    return false;
  }

  AgileStatus next = {};
  next.configured = true;
  for (JsonObjectConst r : doc["results"].as<JsonArrayConst>()) {
    // Some tariffs list direct debit and other payment prices separately.
    const char* pay = r["payment_method"] | "";
    if (strcmp(pay, "NON_DIRECT_DEBIT") == 0) continue;
    if (next.count >= AGILE_MAX_SLOTS || !r["value_inc_vat"].is<float>()) continue;
    time_t start = utcFromIso(r["valid_from"] | "");
    if (!start || start + 1800 <= now) continue;  // already over
    next.slots[next.count++] = {start, r["value_inc_vat"].as<float>()};
  }
  // The API lists newest first; sort oldest first.
  for (int i = 1; i < next.count; i++) {
    AgileSlot s = next.slots[i];
    int j = i - 1;
    while (j >= 0 && next.slots[j].start > s.start) {
      next.slots[j + 1] = next.slots[j];
      j--;
    }
    next.slots[j + 1] = s;
  }
  if (next.count == 0) {
    storeProblem("No prices");
    return false;
  }
  next.ok = next.hasData = true;
  lockData();
  status = next;
  unlockData();
  return true;
}

}  // namespace

void agileSnapshot(AgileStatus& out) {
  lockData();
  out = status;
  unlockData();
}

bool agileConfigured() {
  lockData();
  bool c = integrations.agileRegion[0] != 0;
  unlockData();
  return c;
}

int agileSlotAt(const AgileStatus& s, time_t t) {
  for (int i = 0; i < s.count; i++) {
    if (t >= s.slots[i].start && t < s.slots[i].start + 1800) return i;
  }
  return -1;
}

uint16_t agilePriceColor(float p) {
  if (p <= 0.0f) return 0x5D9F;   // paid to use it: light blue
  if (p < 15.0f) return COL_GREEN;
  if (p < 25.0f) return COL_YELLOW;
  if (p < 35.0f) return 0xFD20;   // orange
  return COL_RED;
}

String agilePriceText(float p) {
  return String(p, 1) + "p";
}

void agileRefreshNow() {
  refreshRequested = true;
}

void ensureAgile() {
  IntegrationConfig cfg = integrationsSnapshot();
  bool configured = cfg.agileRegion[0] != 0;
  lockData();
  if (status.configured != configured) status = AgileStatus{};
  status.configured = configured;
  // Drop slots that are over, so the list starts with the current one.
  time_t now = time(nullptr);
  int over = 0;
  while (over < status.count && status.slots[over].start + 1800 <= now) over++;
  if (over > 0) {
    memmove(status.slots, status.slots + over, sizeof(AgileSlot) * (status.count - over));
    status.count -= over;
  }
  bool empty = status.count == 0;
  unlockData();
  if (!configured) return;

  bool due = refreshRequested || now - lastFetch >= (time_t)AGILE_INTERVAL_SEC;
  if (empty && now - lastFetch >= 60) due = true;  // ran out of prices: retry each minute
  if (!due) return;
  refreshRequested = false;
  lastFetch = now;
  if (fetchPrices(cfg)) dataDirty = true;
}

const char* agileRegionName(char region) {
  switch (region) {
    case 'A': return "Eastern England";
    case 'B': return "East Midlands";
    case 'C': return "London";
    case 'D': return "Merseyside and North Wales";
    case 'E': return "West Midlands";
    case 'F': return "North East England";
    case 'G': return "North West England";
    case 'H': return "Southern England";
    case 'J': return "South East England";
    case 'K': return "South Wales";
    case 'L': return "South West England";
    case 'M': return "Yorkshire";
    case 'N': return "South Scotland";
    case 'P': return "North Scotland";
    default:  return "";
  }
}
