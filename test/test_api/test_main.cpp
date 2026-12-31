#include <ArduinoJson.h>
#include <unity.h>

#include <string>

#include "api.h"
#include "config.h"
#include "../memory_storage.h"
#include "time_format.h"

using namespace guestmap;

// A small place list matching web/mock/places.ts (mock IDs). Sorted by latitude.
static const PlaceLocation kLocations[] = {
    {8, 41.8456f, -87.7539f},
    {7, 41.8781f, -87.6298f},
    {1, 44.0247f, -88.5426f},
    {16, 51.5074f, -0.1278f},
};
static const PlaceInfo kInfo[] = {
    {"Cicero", "Illinois", "US"},
    {"Chicago", "Illinois", "US"},
    {"Oshkosh", "Wisconsin", "US"},
    {"London", "England", "GB"},
};

static const int64_t kNow = 1800468240;  // 2027-01-20T18:04:00Z
static const int64_t kDay = 86400;

static PlaceStore* store = nullptr;
static RateLimiter* limiter = nullptr;
static MemoryStorage* storage = nullptr;
static DropLog* dropLog = nullptr;
static ApiContext* ctx = nullptr;

void setUp() {
  store = new PlaceStore(kLocations, kInfo, 4);
  limiter = new RateLimiter(config::kDropCooldownSeconds, config::kRateLimitMaxClients);
  storage = new MemoryStorage();
  dropLog = new DropLog(*storage, *store);
  dropLog->load();
  ctx = new ApiContext{*store, *limiter, *dropLog, config::kRecentWindowDays, config::kMaxSnapKm, config::kMaxRequestBodyBytes};
}

void tearDown() {
  delete ctx;
  delete dropLog;
  delete storage;
  delete limiter;
  delete store;
}

// ---- helpers ----

static Request get(const char* path, const char* query = "") {
  Request r;
  r.method = Method::Get;
  r.path = path;
  r.query = query;
  r.clientIp = "203.0.113.5";
  r.nowUnix = kNow;
  return r;
}

static Request drop(const std::string& body, const char* ip = "203.0.113.5", int64_t now = kNow) {
  Request r;
  r.method = Method::Post;
  r.path = "/api/drops";
  r.body = body;
  r.contentLength = body.size();
  r.clientIp = ip;
  r.nowUnix = now;
  return r;
}

static JsonDocument parse(const Response& res) {
  JsonDocument doc;
  TEST_ASSERT_EQUAL_MESSAGE(DeserializationError::Ok, deserializeJson(doc, res.body).code(), res.body.c_str());
  return doc;
}

static void assertError(const Response& res, int status, const char* code) {
  TEST_ASSERT_EQUAL_INT(status, res.status);
  JsonDocument doc = parse(res);
  TEST_ASSERT_EQUAL_STRING(code, doc["error"].as<const char*>());
  TEST_ASSERT_TRUE(doc["message"].is<const char*>());
  TEST_ASSERT_EQUAL_STRING("no-store", res.cacheControl.c_str());
}

// ---- GET /api/whereami ----

void test_whereami_rounds_cloudflare_location() {
  Request r = get("/api/whereami");
  r.cfLatitude = "44.0247";
  r.cfLongitude = "-88.5426";
  Response res = handleApi(r, *ctx);
  TEST_ASSERT_EQUAL_INT(200, res.status);
  TEST_ASSERT_EQUAL_STRING("no-store", res.cacheControl.c_str());
  JsonDocument doc = parse(res);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 44.0, doc["suggestion"]["lat"].as<double>());
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, -88.5, doc["suggestion"]["lon"].as<double>());
}

void test_whereami_without_location_returns_null() {
  Response res = handleApi(get("/api/whereami"), *ctx);
  TEST_ASSERT_EQUAL_INT(200, res.status);
  TEST_ASSERT_TRUE(parse(res)["suggestion"].isNull());
}

void test_whereami_ignores_junk_or_out_of_range_headers() {
  Request junk = get("/api/whereami");
  junk.cfLatitude = "44.0abc";
  junk.cfLongitude = "-88.5";
  TEST_ASSERT_TRUE(parse(handleApi(junk, *ctx))["suggestion"].isNull());

  Request outOfRange = get("/api/whereami");
  outOfRange.cfLatitude = "95";
  outOfRange.cfLongitude = "0";
  TEST_ASSERT_TRUE(parse(handleApi(outOfRange, *ctx))["suggestion"].isNull());
}

// ---- POST /api/drops ----

void test_drop_snaps_and_counts() {
  Response res = handleApi(drop("{\"lat\":44.03,\"lon\":-88.55}"), *ctx);
  TEST_ASSERT_EQUAL_INT(201, res.status);
  TEST_ASSERT_EQUAL_STRING("no-store", res.cacheControl.c_str());
  JsonDocument doc = parse(res);
  TEST_ASSERT_EQUAL_UINT32(1, doc["place"]["id"].as<uint32_t>());
  TEST_ASSERT_EQUAL_STRING("Oshkosh", doc["place"]["name"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("Wisconsin", doc["place"]["region"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("US", doc["place"]["country"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT32(1, doc["place"]["count"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(1, doc["place"]["recentCount"].as<uint32_t>());
  TEST_ASSERT_DOUBLE_WITHIN(0.0001, 44.0247, doc["place"]["lat"].as<double>());
}

void test_drop_accepts_whole_number_coordinates() {
  Response res = handleApi(drop("{\"lat\":44,\"lon\":-88}"), *ctx);
  TEST_ASSERT_EQUAL_INT(201, res.status);
}

void test_drop_rejects_bad_bodies() {
  assertError(handleApi(drop("not json"), *ctx), 400, "invalid_coordinates");
  assertError(handleApi(drop("[1,2]"), *ctx), 400, "invalid_coordinates");
  assertError(handleApi(drop("{\"lat\":\"44\",\"lon\":-88}"), *ctx), 400, "invalid_coordinates");
  assertError(handleApi(drop("{\"lat\":44}"), *ctx), 400, "invalid_coordinates");
  assertError(handleApi(drop("{\"lat\":95,\"lon\":0}"), *ctx), 400, "invalid_coordinates");
}

void test_drop_rejects_large_bodies() {
  const std::string big(config::kMaxRequestBodyBytes + 1, ' ');
  assertError(handleApi(drop(big), *ctx), 413, "body_too_large");

  // The adapter may skip reading an oversized body; the declared length alone is enough.
  Request declared = drop("");
  declared.contentLength = 100000;
  assertError(handleApi(declared, *ctx), 413, "body_too_large");
}

void test_second_drop_from_same_visitor_is_rate_limited() {
  TEST_ASSERT_EQUAL_INT(201, handleApi(drop("{\"lat\":44.03,\"lon\":-88.55}"), *ctx).status);
  Response res = handleApi(drop("{\"lat\":44.03,\"lon\":-88.55}", "203.0.113.5", kNow + 10), *ctx);
  assertError(res, 429, "rate_limited");
  TEST_ASSERT_EQUAL_INT64(config::kDropCooldownSeconds - 10, res.retryAfterSeconds);

  // Another visitor isn't affected, and the first can drop again after the cooldown.
  TEST_ASSERT_EQUAL_INT(201, handleApi(drop("{\"lat\":41.88,\"lon\":-87.63}", "198.51.100.9", kNow + 10), *ctx).status);
  TEST_ASSERT_EQUAL_INT(201, handleApi(drop("{\"lat\":44.03,\"lon\":-88.55}", "203.0.113.5", kNow + config::kDropCooldownSeconds), *ctx).status);
}

void test_drop_far_from_any_place_is_rejected_without_using_the_cooldown() {
  assertError(handleApi(drop("{\"lat\":0,\"lon\":-150}"), *ctx), 422, "no_place_nearby");
  TEST_ASSERT_EQUAL_INT(201, handleApi(drop("{\"lat\":44.03,\"lon\":-88.55}"), *ctx).status);
}

// ---- GET /api/places ----

void test_places_all_and_recent() {
  // Oshkosh: one drop 40 days ago and one today. Chicago: one drop 5 days ago.
  store->addDrop(2, dayFromUnixSeconds(kNow - 40 * kDay));
  store->addDrop(2, dayFromUnixSeconds(kNow));
  store->addDrop(1, dayFromUnixSeconds(kNow - 5 * kDay));

  Response all = handleApi(get("/api/places", "view=all"), *ctx);
  TEST_ASSERT_EQUAL_INT(200, all.status);
  TEST_ASSERT_EQUAL_STRING("public, max-age=60", all.cacheControl.c_str());
  JsonDocument a = parse(all);
  TEST_ASSERT_EQUAL_STRING("all", a["view"].as<const char*>());
  TEST_ASSERT_EQUAL_INT(config::kRecentWindowDays, a["windowDays"].as<int>());
  TEST_ASSERT_EQUAL_STRING("2027-01-20T18:04:00Z", a["generatedAt"].as<const char*>());
  TEST_ASSERT_EQUAL_size_t(2, a["places"].size());
  TEST_ASSERT_EQUAL_STRING("Oshkosh", a["places"][1]["name"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT32(1, a["places"][0]["count"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(2, a["places"][1]["count"].as<uint32_t>());

  JsonDocument r = parse(handleApi(get("/api/places", "view=recent"), *ctx));
  TEST_ASSERT_EQUAL_STRING("recent", r["view"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT32(1, r["places"][1]["count"].as<uint32_t>());  // the 40-day-old Oshkosh drop is out
}

void test_places_leaves_out_places_with_no_recent_drops() {
  store->addDrop(3, dayFromUnixSeconds(kNow - 60 * kDay));  // London, long ago
  JsonDocument r = parse(handleApi(get("/api/places", "view=recent"), *ctx));
  TEST_ASSERT_EQUAL_size_t(0, r["places"].size());
  JsonDocument a = parse(handleApi(get("/api/places"), *ctx));  // view defaults to all
  TEST_ASSERT_EQUAL_STRING("all", a["view"].as<const char*>());
  TEST_ASSERT_EQUAL_size_t(1, a["places"].size());
}

void test_places_reads_view_among_other_parameters() {
  JsonDocument r = parse(handleApi(get("/api/places", "x=1&view=recent"), *ctx));
  TEST_ASSERT_EQUAL_STRING("recent", r["view"].as<const char*>());
}

void test_places_rejects_unknown_view() {
  assertError(handleApi(get("/api/places", "view=weekly"), *ctx), 400, "unknown_view");
}

// ---- routing ----

void test_unknown_path_and_wrong_method_are_not_found() {
  assertError(handleApi(get("/api/nope"), *ctx), 404, "not_found");
  Request postPlaces = get("/api/places");
  postPlaces.method = Method::Post;
  assertError(handleApi(postPlaces, *ctx), 404, "not_found");
  Request getDrops = get("/api/drops");
  assertError(handleApi(getDrops, *ctx), 404, "not_found");
}

// ---- helpers in their own modules ----

void test_iso_time_format() {
  TEST_ASSERT_EQUAL_STRING("1970-01-01T00:00:00Z", formatIsoUtc(0).c_str());
  TEST_ASSERT_EQUAL_STRING("2027-01-20T18:04:00Z", formatIsoUtc(1800468240).c_str());
  TEST_ASSERT_EQUAL_STRING("2028-02-29T00:00:00Z", formatIsoUtc(1835395200).c_str());
  TEST_ASSERT_EQUAL_STRING("1969-12-31T23:59:59Z", formatIsoUtc(-1).c_str());
}

void test_rate_limiter_memory_is_bounded() {
  RateLimiter small(60, 3);
  for (int i = 0; i < 10; ++i) small.record("client-" + std::to_string(i), kNow);
  TEST_ASSERT_TRUE(small.trackedClients() <= 3);
  TEST_ASSERT_EQUAL_INT64(60, small.retryAfter("client-9", kNow));  // the newest is still remembered
}

void test_drop_that_cannot_be_saved_is_an_error_without_using_the_cooldown() {
  storage->failAppends = true;
  TEST_ASSERT_EQUAL_INT(503, handleApi(drop("{\"lat\":44.02,\"lon\":-88.54}"), *ctx).status);
  storage->failAppends = false;
  TEST_ASSERT_EQUAL_INT(201, handleApi(drop("{\"lat\":44.02,\"lon\":-88.54}"), *ctx).status);
}

void test_places_is_unavailable_when_saved_drops_did_not_load() {
  storage->failReads = true;
  DropLog unloaded(*storage, *store);
  unloaded.load();
  ApiContext broken{*store, *limiter, unloaded, config::kRecentWindowDays, config::kMaxSnapKm, config::kMaxRequestBodyBytes};
  TEST_ASSERT_EQUAL_INT(503, handleApi(get("/api/places"), broken).status);
}

void test_rate_limiter_forgets_addresses_once_their_cooldown_passes() {
  RateLimiter limiter60(60, 100);
  limiter60.record("early", kNow);
  limiter60.record("late", kNow + 30);
  limiter60.forgetExpired(kNow + 59);
  TEST_ASSERT_EQUAL_size_t(2, limiter60.trackedClients());
  limiter60.forgetExpired(kNow + 60);
  TEST_ASSERT_EQUAL_size_t(1, limiter60.trackedClients());
  TEST_ASSERT_EQUAL_INT64(30, limiter60.retryAfter("late", kNow + 60));  // still cooling down
  limiter60.forgetExpired(kNow + 90);
  TEST_ASSERT_EQUAL_size_t(0, limiter60.trackedClients());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_whereami_rounds_cloudflare_location);
  RUN_TEST(test_whereami_without_location_returns_null);
  RUN_TEST(test_whereami_ignores_junk_or_out_of_range_headers);
  RUN_TEST(test_drop_snaps_and_counts);
  RUN_TEST(test_drop_accepts_whole_number_coordinates);
  RUN_TEST(test_drop_rejects_bad_bodies);
  RUN_TEST(test_drop_rejects_large_bodies);
  RUN_TEST(test_second_drop_from_same_visitor_is_rate_limited);
  RUN_TEST(test_drop_far_from_any_place_is_rejected_without_using_the_cooldown);
  RUN_TEST(test_places_all_and_recent);
  RUN_TEST(test_places_leaves_out_places_with_no_recent_drops);
  RUN_TEST(test_places_reads_view_among_other_parameters);
  RUN_TEST(test_places_rejects_unknown_view);
  RUN_TEST(test_unknown_path_and_wrong_method_are_not_found);
  RUN_TEST(test_iso_time_format);
  RUN_TEST(test_rate_limiter_memory_is_bounded);
  RUN_TEST(test_drop_that_cannot_be_saved_is_an_error_without_using_the_cooldown);
  RUN_TEST(test_places_is_unavailable_when_saved_drops_did_not_load);
  RUN_TEST(test_rate_limiter_forgets_addresses_once_their_cooldown_passes);
  return UNITY_END();
}
