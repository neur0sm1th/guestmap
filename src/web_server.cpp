#include "web_server.h"

#include <Arduino.h>
#include <esp_http_server.h>
#include <esp_idf_version.h>
#include <lwip/sockets.h>

#include <cstring>
#include <string>

#include "api.h"
#include "clock.h"
#include "config.h"
#include "visitor_light.h"

#if !__has_include("generated/web_assets.h")
#error "The front end hasn't been built. Run `npm install` and `npm run build` in web/, then build the firmware again."
#endif
#include "generated/web_assets.h"

namespace {

constexpr std::size_t kMaxDiscardBytes = 4096;
constexpr uint32_t kForgetEveryMs = 15000;

// The default is 1024 bytes for all of a request's headers together, which a browser's
// headers plus the ones Cloudflare adds can go over. Memory is used only as needed.
constexpr std::size_t kMaxHeaderBytes = 8192;

esp_err_t sendError(httpd_req_t* req, const char* status, const char* json) {
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, json);
}

const char* statusLine(int status) {
  switch (status) {
    case 200: return "200 OK";
    case 201: return "201 Created";
    case 400: return "400 Bad Request";
    case 404: return "404 Not Found";
    case 413: return "413 Payload Too Large";
    case 422: return "422 Unprocessable Entity";
    case 429: return "429 Too Many Requests";
    case 503: return "503 Service Unavailable";
    default: return "500 Internal Server Error";
  }
}

// A request header's value, or "" when it's absent or too long to be real.
std::string header(httpd_req_t* req, const char* name) {
  char value[64];
  return httpd_req_get_hdr_value_str(req, name, value, sizeof(value)) == ESP_OK ? value : "";
}

// The visitor's address, used only for rate limiting. Cloudflare supplies it;
// on the home network, where there's no Cloudflare, use the caller's own.
std::string clientAddress(httpd_req_t* req) {
  const std::string fromCloudflare = header(req, "CF-Connecting-IP");
  if (!fromCloudflare.empty()) return fromCloudflare;

  sockaddr_in6 peer = {};
  socklen_t length = sizeof(peer);
  if (getpeername(httpd_req_to_sockfd(req), reinterpret_cast<sockaddr*>(&peer), &length) != 0) return "unknown";
  char text[INET6_ADDRSTRLEN] = "";
  if (peer.sin6_family == AF_INET) {
    inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(&peer)->sin_addr, text, sizeof(text));
  } else {
    inet_ntop(AF_INET6, &peer.sin6_addr, text, sizeof(text));
  }
  return text;
}

// Reads the whole request body. False if the connection stalls or closes first.
bool readBody(httpd_req_t* req, std::string* body) {
  body->resize(req->content_len);
  std::size_t received = 0;
  while (received < body->size()) {
    const int n = httpd_req_recv(req, &(*body)[received], body->size() - received);
    if (n <= 0) return false;
    received += n;
  }
  return true;
}

// Converts between the server's request and response types and guestmap_core's,
// where the endpoints themselves live (ADR-0002).
esp_err_t handleApiRequest(httpd_req_t* req) {
  const uint32_t start = millis();
  auto& context = *static_cast<guestmap::ApiContext*>(req->user_ctx);

  guestmap::Request request;
  if (!clockNow(&request.nowUnix)) {
    return sendError(req, "503 Service Unavailable",
                     R"({"error":"unavailable","message":"Guestmap is still starting up. Try again in a few seconds."})");
  }

  const std::string uri = req->uri;
  const std::size_t queryStart = uri.find('?');
  request.path = uri.substr(0, queryStart);
  if (queryStart != std::string::npos) request.query = uri.substr(queryStart + 1);
  request.method = req->method == HTTP_GET    ? guestmap::Method::Get
                   : req->method == HTTP_POST ? guestmap::Method::Post
                                              : guestmap::Method::Other;
  request.contentLength = req->content_len;
  request.clientIp = clientAddress(req);
  request.cfLatitude = header(req, "CF-IPLatitude");
  request.cfLongitude = header(req, "CF-IPLongitude");

  // An oversized body is never read; handleApi answers it with 413.
  if (req->content_len <= context.maxBodyBytes && !readBody(req, &request.body)) return ESP_FAIL;

  const guestmap::Response response = guestmap::handleApi(request, context);
  if (response.status == 201) visitorLightFlash();  // only a saved drop answers 201

  httpd_resp_set_status(req, statusLine(response.status));
  httpd_resp_set_type(req, "application/json; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", response.cacheControl.c_str());
  const std::string retryAfter = std::to_string(static_cast<long>(response.retryAfterSeconds));
  if (response.retryAfterSeconds > 0) httpd_resp_set_hdr(req, "Retry-After", retryAfter.c_str());
  const esp_err_t result = httpd_resp_send(req, response.body.data(), response.body.size());

  // The visitor's address and coordinates are deliberately left out.
  Serial.printf("%s %s -> %d (%u ms)\n", request.method == guestmap::Method::Post ? "POST" : "GET",
                request.path.c_str(), response.status, static_cast<unsigned>(millis() - start));

  // The server normally reads and discards what's left of a body. Close the
  // connection instead if that would mean sitting through a huge one.
  return req->content_len > kMaxDiscardBytes ? ESP_FAIL : result;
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

bool addRoute(httpd_handle_t server, const char* uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*),
              void* context = nullptr) {
  httpd_uri_t route = {};
  route.uri = uri;
  route.method = method;
  route.handler = handler;
  route.user_ctx = context;
  return httpd_register_uri_handler(server, &route) == ESP_OK;
}

httpd_handle_t server = nullptr;

guestmap::RateLimiter limiter(guestmap::config::kDropCooldownSeconds, guestmap::config::kRateLimitMaxClients);

// Runs on the server's own task, which is the only one allowed to use the limiter.
void forgetExpiredAddresses(void*) {
  int64_t now = 0;
  if (clockNow(&now)) limiter.forgetExpired(now);
}

}  // namespace

bool webServerBegin(guestmap::PlaceStore& store, guestmap::DropLog& log) {
  static guestmap::ApiContext context{
      store, limiter, log, guestmap::config::kRecentWindowDays, guestmap::config::kMaxSnapKm,
      guestmap::config::kMaxRequestBodyBytes};

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.stack_size = 12288;
  config.lru_purge_enable = true;  // drop the oldest idle connection when full
  config.uri_match_fn = httpd_uri_match_wildcard;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
  config.max_req_hdr_len = kMaxHeaderBytes;
#else
#warning "This ESP32 platform is too old to raise the request header limit. Requests through Cloudflare may fail."
#endif

  if (httpd_start(&server, &config) != ESP_OK) return false;

  // The first match wins, so the catch-all for static files goes last.
  return addRoute(server, "/api/*", HTTP_GET, handleApiRequest, &context) &&
         addRoute(server, "/api/*", HTTP_POST, handleApiRequest, &context) &&
         addRoute(server, "/*", HTTP_GET, handleStatic);
}

void webServerLoop() {
  static uint32_t lastMs = 0;
  if (server == nullptr || millis() - lastMs < kForgetEveryMs) return;
  lastMs = millis();
  httpd_queue_work(server, forgetExpiredAddresses, nullptr);
}
