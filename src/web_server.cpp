#include "web_server.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_http_server.h>

namespace {

// Placeholder until the real page is embedded (ADR-0003).
constexpr char kHelloPage[] = R"html(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Guestmap</title>
<style>
  body { font: 18px/1.5 system-ui, sans-serif; max-width: 32rem; margin: 15vh auto; padding: 0 1rem; }
  h1 { color: #ff2d87; }
</style>
</head>
<body>
<h1>Hello from Guestmap</h1>
<p>This page was served by a microcontroller on a shelf in Oshkosh, WI.</p>
<p>Up for %lu seconds. Signal %d dBm. Free memory %u KB.</p>
</body>
</html>
)html";

esp_err_t handleRoot(httpd_req_t* req) {
  char body[sizeof(kHelloPage) + 48];
  snprintf(body, sizeof(body), kHelloPage, static_cast<unsigned long>(millis() / 1000),
           static_cast<int>(WiFi.RSSI()), static_cast<unsigned>(ESP.getFreeHeap() / 1024));
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, body);
}

}  // namespace

bool webServerBegin() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.stack_size = 8192;
  config.lru_purge_enable = true;  // drop the oldest idle connection when full

  httpd_handle_t server = nullptr;
  if (httpd_start(&server, &config) != ESP_OK) return false;

  httpd_uri_t root = {};
  root.uri = "/";
  root.method = HTTP_GET;
  root.handler = handleRoot;
  return httpd_register_uri_handler(server, &root) == ESP_OK;
}
