#include "api.h"

#include <ArduinoJson.h>

#include <cerrno>
#include <cstdlib>

#include "config.h"
#include "geo.h"
#include "time_format.h"

namespace guestmap {

namespace {

const char kPublicCache[] = "public, max-age=60";

Response jsonResponse(int status, const JsonDocument& doc, const char* cacheControl = "no-store") {
  Response r;
  r.status = status;
  r.cacheControl = cacheControl;
  serializeJson(doc, r.body);
  return r;
}

Response errorResponse(int status, const char* code, const char* message) {
  JsonDocument doc;
  doc["error"] = code;
  doc["message"] = message;
  return jsonResponse(status, doc);
}

// Parses a whole string as a finite number; false for "", junk, or trailing text.
bool parseNumber(const std::string& text, double* out) {
  if (text.empty()) return false;
  errno = 0;
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (errno != 0 || end != text.c_str() + text.size()) return false;
  *out = value;
  return true;
}

// Value of `key` in a query string like "view=recent&x=1"; "" when absent.
std::string queryParam(const std::string& query, const std::string& key) {
  size_t start = 0;
  while (start <= query.size()) {
    size_t end = query.find('&', start);
    if (end == std::string::npos) end = query.size();
    const std::string pair = query.substr(start, end - start);
    const size_t eq = pair.find('=');
    if (pair.substr(0, eq) == key) {
      return eq == std::string::npos ? std::string() : pair.substr(eq + 1);
    }
    start = end + 1;
  }
  return std::string();
}

void writePlace(JsonObject obj, const PlaceStore& store, size_t index, uint32_t count) {
  const PlaceLocation& loc = store.location(index);
  const PlaceInfo& info = store.info(index);
  obj["id"] = loc.id;
  obj["name"] = info.name;
  obj["region"] = info.region;
  obj["country"] = info.country;
  obj["lat"] = loc.lat;
  obj["lon"] = loc.lon;
  obj["count"] = count;
}

Response handleWhereAmI(const Request& req) {
  JsonDocument doc;
  double lat = 0;
  double lon = 0;
  if (parseNumber(req.cfLatitude, &lat) && parseNumber(req.cfLongitude, &lon) && isValidCoord(lat, lon)) {
    const Coord rounded = roundCoord({lat, lon}, config::kSuggestionDecimals);
    JsonObject suggestion = doc["suggestion"].to<JsonObject>();
    suggestion["lat"] = rounded.lat;
    suggestion["lon"] = rounded.lon;
  } else {
    doc["suggestion"] = nullptr;
  }
  return jsonResponse(200, doc);
}

Response handleDrop(const Request& req, ApiContext& ctx) {
  if (req.contentLength > ctx.maxBodyBytes || req.body.size() > ctx.maxBodyBytes) {
    return errorResponse(413, "body_too_large", "Request body is too large.");
  }

  JsonDocument body;
  if (deserializeJson(body, req.body) != DeserializationError::Ok || !body.is<JsonObject>()) {
    return errorResponse(400, "invalid_coordinates", "Body must be JSON with lat and lon.");
  }
  if (!body["lat"].is<double>() || !body["lon"].is<double>()) {
    return errorResponse(400, "invalid_coordinates", "lat and lon must be numbers.");
  }
  const double lat = body["lat"].as<double>();
  const double lon = body["lon"].as<double>();
  if (!isValidCoord(lat, lon)) {
    return errorResponse(400, "invalid_coordinates", "lat and lon must be valid decimal degrees.");
  }

  const int64_t wait = ctx.limiter.retryAfter(req.clientIp, req.nowUnix);
  if (wait > 0) {
    Response r = errorResponse(429, "rate_limited", "One drop at a time. Try again in a little while.");
    r.retryAfterSeconds = wait;
    return r;
  }

  size_t index = 0;
  if (!ctx.store.snap({lat, lon}, ctx.maxSnapKm, &index)) {
    return errorResponse(422, "no_place_nearby", "There's no named place close enough to that spot.");
  }

  const DayNumber today = dayFromUnixSeconds(req.nowUnix);
  const PlaceCounts* counts = ctx.log.record(index, today);
  if (counts == nullptr) {
    return errorResponse(503, "unavailable", "Your drop couldn't be saved. Please try again later.");
  }
  ctx.limiter.record(req.clientIp, req.nowUnix);

  JsonDocument doc;
  JsonObject place = doc["place"].to<JsonObject>();
  writePlace(place, ctx.store, index, counts->allTime());
  place["recentCount"] = counts->recent(today, ctx.recentWindowDays);
  return jsonResponse(201, doc);
}

Response handlePlaces(const Request& req, ApiContext& ctx) {
  // An empty map would look like the drops were gone, so say what's really wrong.
  if (!ctx.log.ready()) return errorResponse(503, "unavailable", "The saved drops couldn't be loaded.");

  std::string view = queryParam(req.query, "view");
  if (view.empty()) view = "all";
  if (view != "all" && view != "recent") {
    return errorResponse(400, "unknown_view", "view must be 'all' or 'recent'.");
  }
  const bool recent = view == "recent";
  const DayNumber today = dayFromUnixSeconds(req.nowUnix);

  JsonDocument doc;
  doc["view"] = view;
  doc["windowDays"] = ctx.recentWindowDays;
  doc["generatedAt"] = formatIsoUtc(req.nowUnix);
  JsonArray places = doc["places"].to<JsonArray>();
  for (const auto& entry : ctx.store.counts()) {
    const uint32_t count = recent ? entry.second.recent(today, ctx.recentWindowDays) : entry.second.allTime();
    if (count == 0) continue;
    writePlace(places.add<JsonObject>(), ctx.store, entry.first, count);
  }
  return jsonResponse(200, doc, kPublicCache);
}

}  // namespace

Response handleApi(const Request& request, ApiContext& context) {
  if (request.path == "/api/whereami" && request.method == Method::Get) return handleWhereAmI(request);
  if (request.path == "/api/drops" && request.method == Method::Post) return handleDrop(request, context);
  if (request.path == "/api/places" && request.method == Method::Get) return handlePlaces(request, context);
  return errorResponse(404, "not_found", "No such endpoint.");
}

}  // namespace guestmap
