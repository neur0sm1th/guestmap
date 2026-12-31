#include "web_server.h"

#include <esp_http_server.h>

#include <cstring>

#if !__has_include("generated/web_assets.h")
#error "The front end hasn't been built. Run `npm install` and `npm run build` in web/, then build the firmware again."
#endif
#include "generated/web_assets.h"

namespace {

esp_err_t sendError(httpd_req_t* req, const char* status, const char* json) {
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, json);
}

// Stands in for the endpoints in docs/api/api-v1.md until they're connected.
esp_err_t handleApi(httpd_req_t* req) {
  return sendError(req, "503 Service Unavailable",
                   R"({"error":"unavailable","message":"The map data isn't connected yet."})");
}

// Serves the embedded front end (ADR-0003).
esp_err_t handleStatic(httpd_req_t* req) {
  const std::size_t pathLength = strcspn(req->uri, "?");  // ignore any query string

  for (const auto& asset : web_assets::kAssets) {
    if (strlen(asset.path) != pathLength || strncmp(asset.path, req->uri, pathLength) != 0) continue;
    httpd_resp_set_type(req, asset.contentType);
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(req, "Cache-Control", asset.cacheControl);
    return httpd_resp_send(req, reinterpret_cast<const char*>(asset.data), asset.size);
  }
  return sendError(req, "404 Not Found", R"({"error":"not_found","message":"There's nothing at this address."})");
}

bool addRoute(httpd_handle_t server, const char* uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*)) {
  httpd_uri_t route = {};
  route.uri = uri;
  route.method = method;
  route.handler = handler;
  return httpd_register_uri_handler(server, &route) == ESP_OK;
}

}  // namespace

bool webServerBegin() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.stack_size = 8192;
  config.lru_purge_enable = true;  // drop the oldest idle connection when full
  config.uri_match_fn = httpd_uri_match_wildcard;

  httpd_handle_t server = nullptr;
  if (httpd_start(&server, &config) != ESP_OK) return false;

  // The first match wins, so the catch-all for static files goes last.
  return addRoute(server, "/api/*", HTTP_GET, handleApi) &&
         addRoute(server, "/api/*", HTTP_POST, handleApi) &&
         addRoute(server, "/*", HTTP_GET, handleStatic);
}
