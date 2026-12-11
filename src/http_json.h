// HTTP(S) requests that parse the JSON reply straight from the connection.
#pragma once

constexpr int HTTP_JSON_BAD_REPLY = -100;  // the server answered 200 but not with usable JSON

// HTTPS certificates are not checked: the device has no certificate store, and
// home servers use self-signed ones.
struct HttpJsonRequest {
  const char* url;
  const char* body = nullptr;  // set = POST this, else GET
  const char* bodyType = "application/json";
  const JsonDocument* filter = nullptr;  // keeps only the fields you need
  // Up to two headers; an empty or missing value leaves one out.
  const char* headerName[2] = {nullptr, nullptr};
  const char* headerValue[2] = {nullptr, nullptr};
  // For HTTP basic auth: both are used when the password is set.
  const char* user = nullptr;
  const char* password = nullptr;
  // Copies a header of the reply, whatever the status (e.g. Set-Cookie).
  const char* replyHeader = nullptr;
  char* replyValue = nullptr;
  size_t replyValueSize = 0;
};

// Returns the HTTP status (200 = doc filled in), a negative HTTPClient error
// for connection problems, or HTTP_JSON_BAD_REPLY.
int httpJson(const HttpJsonRequest& request, JsonDocument& doc);

// The common case: a GET with at most one header.
int httpGetJson(const char* url, JsonDocument& doc, const char* authorization = nullptr,
                const JsonDocument* filter = nullptr, const char* authHeader = "Authorization");

// "http://host:port/path" or "host:port" -> "http://host:port" (https:// is kept).
void httpBaseUrl(const char* in, char* out, size_t size);
String urlEncode(const char* s);
