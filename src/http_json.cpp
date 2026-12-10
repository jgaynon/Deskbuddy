// HTTP(S) GET that parses the JSON reply straight from the connection.
#include "app.h"

int httpGetJson(const char* url, JsonDocument& doc, const char* authorization, const JsonDocument* filter,
                const char* authHeader) {
  if (WiFi.status() != WL_CONNECTED) return HTTPC_ERROR_NOT_CONNECTED;

  bool https = strncmp(url, "https://", 8) == 0;
  WiFiClientSecure secureClient;
  WiFiClient plainClient;
  if (https) secureClient.setInsecure();

  HTTPClient http;
  http.useHTTP10(true);  // HTTP/1.0 means no chunked encoding, so the stream is plain JSON
  http.setTimeout(8000);
  http.setConnectTimeout(5000);
  bool started = https ? http.begin(secureClient, url) : http.begin(plainClient, url);
  if (!started) return HTTPC_ERROR_CONNECTION_REFUSED;
  if (authorization) http.addHeader(authHeader, authorization);

  MemNow before = memNow();
  char host[17];
  urlHost(url, host, sizeof(host));
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    memTraceFrom(before, TRACE_FAIL, host, code);
    http.end();
    return code;
  }

  DeserializationError err = filter
    ? deserializeJson(doc, http.getStream(), DeserializationOption::Filter(*filter))
    : deserializeJson(doc, http.getStream());
  http.end();
  if (err) {
    Serial.printf("%s: bad JSON: %s\n", host, err.c_str());
    memTraceFrom(before, TRACE_FAIL, host, HTTP_JSON_BAD_REPLY - (int)err.code());  // -101 and down: ArduinoJson's reason
    return HTTP_JSON_BAD_REPLY;
  }
  memTraceFrom(before, TRACE_GET, host, (int32_t)(millis() - before.ms));
  return HTTP_CODE_OK;
}
