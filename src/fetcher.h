// Background task that does all network fetching, so downloads never freeze
// the screen or touch handling.
#pragma once

void startBackgroundFetcher();
void requestFetchAll();  // refresh everything soon (after WiFi connects or settings change)
