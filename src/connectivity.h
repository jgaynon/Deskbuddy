// WiFi (setup portal, reconnects), mDNS, network OTA, update rollback, and their screens.
#pragma once

class WiFiManager;

String firmwareImageId();

String otaImageState();
void confirmOtaImageWhenHealthy();
void drawInfoScreen(const char* title);
void showSetupPortalScreen();
void showUpdateScreen(const String& source);
void drawUpdateProgress(int percent, const String& detail);
void configureWiFiManager(WiFiManager& wm);
void startNetworkServices();
void stopNetworkServices();
void restartNetworkServices();
void beginWiFiConnect();
void connectWiFiAtBoot();
void runSetupPortalNow();
void onWiFiConnected();
void updateWiFiConnectionState();
void setWifiEnabled(bool enabled);
void handleNetworkServices();
