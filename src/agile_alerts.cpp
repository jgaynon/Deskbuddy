// Decides when to pop up about cheap electricity:
//   - a heads-up when new prices come out, saying when the cheapest two hours are
//   - when those two hours start
//   - when the price reaches the level set on the web page
// Nothing pops up in the quiet hours. What is still true when they end pops up then.
#include "app.h"

namespace {

// Another day of prices moves the end of the list by far more than this; a few
// late half hours don't.
constexpr time_t NEW_PRICES_SEC = 6 * 3600;

enum AlertType : uint8_t { ALERT_NONE, ALERT_NEW_PRICES, ALERT_CHEAPEST, ALERT_BELOW };

// Touched only by the fetch task.
time_t pricesEnd = 0;        // when the prices seen so far run out
bool headsUpDue = false;     // new prices came out and haven't been announced
time_t cheapestDoneUntil = 0;  // end of the last cheapest window announced
time_t belowDoneUntil = 0;     // end of the last stretch announced as below the level

// Guarded by dataMutex.
time_t cheapestStart = 0;  // the cheapest two hours; kept once they have started
float cheapestPrice = 0;
struct {
  AlertType type;
  time_t start, end;
  float price;
} pending = {};

bool quietAt(time_t t, int from, int to) {
  if (from == to) return false;
  struct tm local;
  localtime_r(&t, &local);
  return from < to ? local.tm_hour >= from && local.tm_hour < to
                   : local.tm_hour >= from || local.tm_hour < to;  // past midnight
}

}  // namespace

// Called by the fetch task with dataMutex held.
void agileCheckAlerts(const AgileStatus& s, const IntegrationConfig& cfg, time_t now) {
  int idx = agileSlotAt(s, now);
  if (idx < 0) return;

  time_t end = s.slots[s.count - 1].start + 1800;
  // The first prices after a start aren't news: they may be hours old.
  bool newPrices = pricesEnd && end >= pricesEnd + NEW_PRICES_SEC;
  if (newPrices) headsUpDue = true;
  if (end > pricesEnd) pricesEnd = end;

  // "The cheapest from now on" changes when the cheapest part is over, so once the
  // window has started, stay with it until there are new prices.
  if (newPrices || now < cheapestStart || !cheapestStart) {
    int i = agileCheapestWindow(s, idx, cheapestPrice);
    cheapestStart = i >= 0 ? s.slots[i].start : 0;
  }

  if (pending.type != ALERT_NONE || quietAt(now, cfg.agileQuietFrom, cfg.agileQuietTo)) return;

  float price = s.slots[idx].price;
  time_t cheapestEnd = cheapestStart + AGILE_CHEAP_SLOTS * 1800;
  bool inCheapest = cheapestStart && now >= cheapestStart && now < cheapestEnd;
  if (cfg.agileAlertBelow != AGILE_BELOW_OFF && price <= cfg.agileAlertBelow) {
    time_t stretchEnd = s.slots[idx].start + 1800;
    for (int i = idx + 1; i < s.count && s.slots[i].start == stretchEnd && s.slots[i].price <= cfg.agileAlertBelow; i++) {
      stretchEnd += 1800;
    }
    bool sameStretch = belowDoneUntil >= s.slots[idx].start;  // it may have grown with new prices
    belowDoneUntil = stretchEnd;
    if (!sameStretch) {
      pending = {ALERT_BELOW, s.slots[idx].start, stretchEnd, price};
      if (inCheapest) cheapestDoneUntil = cheapestEnd;  // one pop-up is enough
      return;
    }
  }

  if (!cfg.agileAlerts) {
    headsUpDue = false;
    return;
  }
  if (inCheapest) {
    if (cheapestStart >= cheapestDoneUntil) {
      pending = {ALERT_CHEAPEST, cheapestStart, cheapestEnd, cheapestPrice};
      cheapestDoneUntil = cheapestEnd;
    }
    headsUpDue = false;
  } else if (headsUpDue) {
    if (cheapestStart > now) pending = {ALERT_NEW_PRICES, cheapestStart, cheapestEnd, cheapestPrice};
    headsUpDue = false;
  }
}

time_t agileCheapestStart() {
  lockData();
  time_t t = cheapestStart;
  unlockData();
  return t;
}

bool takeAgileAlert(char* title, size_t titleSize, char* detail, size_t detailSize, EventKind& kind) {
  lockData();
  auto alert = pending;
  pending.type = ALERT_NONE;
  unlockData();
  if (alert.type == ALERT_NONE) return false;

  String price = agilePriceText(alert.price);
  String until = formatTimeOfDay(alert.end);
  switch (alert.type) {
    case ALERT_NEW_PRICES: {
      bool today = ymdFromLocal(alert.start) == ymdFromLocal(time(nullptr));
      strlcpy(title, today ? "Cheapest 2h today" : "Cheapest 2h tomorrow", titleSize);
      snprintf(detail, detailSize, "%s - %s, %s", formatTimeOfDay(alert.start).c_str(), until.c_str(), price.c_str());
      kind = EV_INFO;
      return true;
    }
    case ALERT_CHEAPEST:
      strlcpy(title, "Cheapest 2h now", titleSize);
      snprintf(detail, detailSize, "About %s until %s", price.c_str(), until.c_str());
      kind = EV_OK;
      return true;
    default:  // ALERT_BELOW
      strlcpy(title, alert.price <= 0 ? "Free electricity" : "Cheap electricity", titleSize);
      snprintf(detail, detailSize, "%s now, until %s", price.c_str(), until.c_str());
      kind = EV_OK;
      return true;
  }
}
