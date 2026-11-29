// The settings web page (GET /) and saving it (POST /save).
#pragma once

void handleRoot();
void handleSave();
void printScreensPanel(Print& page);
void printIntegrationsPanel(Print& page);
String integrationStatusText(bool configured, bool connected, const char* problem, const String& good);
void printSecretField(Print& page, const char* label, const char* name, bool isSet);
