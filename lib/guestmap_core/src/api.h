#pragma once

// The Guestmap API (docs/api/api-v1.md) as plain functions: a parsed request in,
// a response out. The HTTP server adapter in src/ only converts to and from these
// types, so everything here runs and is tested on the PC.

#include <cstddef>
#include <cstdint>
#include <string>

#include "drop_log.h"
#include "place_store.h"
#include "rate_limiter.h"

namespace guestmap {

enum class Method { Get, Post, Other };

struct Request {
  Method method = Method::Get;
  std::string path;            // e.g. "/api/places"
  std::string query;           // without the '?', e.g. "view=recent"
  std::string body;            // request body as received
  size_t contentLength = 0;    // declared length; the adapter skips reading bodies over the cap
  std::string clientIp;        // from CF-Connecting-IP
  std::string cfLatitude;      // Cloudflare visitor location headers; "" when absent
  std::string cfLongitude;
  int64_t nowUnix = 0;         // current time, Unix seconds (UTC)
};

struct Response {
  int status = 200;
  std::string body;            // always JSON
  std::string cacheControl = "no-store";
  int64_t retryAfterSeconds = 0;  // sent as Retry-After when > 0
};

// Everything the handlers need beyond the request.
struct ApiContext {
  PlaceStore& store;
  RateLimiter& limiter;
  DropLog& log;
  int recentWindowDays;
  double maxSnapKm;
  size_t maxBodyBytes;
};

// Routes a request under /api/ to its handler. Unknown paths get 404 not_found.
Response handleApi(const Request& request, ApiContext& context);

}  // namespace guestmap
