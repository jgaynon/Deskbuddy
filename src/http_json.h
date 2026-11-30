// HTTP(S) GET that parses the JSON reply straight from the connection.
#pragma once

constexpr int HTTP_JSON_BAD_REPLY = -100;  // the server answered 200 but not with usable JSON

// Returns the HTTP status (200 = doc filled in), a negative HTTPClient error
// for connection problems, or HTTP_JSON_BAD_REPLY. HTTPS certificates are not
// checked: the device has no certificate store, and home servers use
// self-signed ones. Optional: an Authorization header (or another header named
// by authHeader) and an ArduinoJson filter that keeps only the fields you need.
int httpGetJson(const char* url, JsonDocument& doc, const char* authorization = nullptr,
                const JsonDocument* filter = nullptr, const char* authHeader = "Authorization");
