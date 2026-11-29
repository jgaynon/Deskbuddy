// Web endpoints: firmware upload, device password, Forget WiFi, AI usage, device info.
#pragma once

String simplePage(const String& title, const String& body);
bool requireDevicePassword();
void handleUpdatePage();
void handleUpdateUpload();
void handleUpdateDone();
void handleDevicePassword();
void handleForgetWiFi();
void handleUsagePost();
void handleUsageGet();
void sendJson(const JsonDocument& doc);
void handleInfoGet();
void handleWidgetPreview();
void setupWebServer();
