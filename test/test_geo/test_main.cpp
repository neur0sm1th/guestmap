#include <unity.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <vector>

#include "config.h"
#include "geo.h"

using guestmap::Coord;
using guestmap::PlaceLocation;

// A few real places (mock IDs), matching web/mock/places.ts. Sorted by latitude.
static const PlaceLocation kPlaces[] = {
    {8, 41.8456f, -87.7539f},  // Cicero
    {7, 41.8781f, -87.6298f},  // Chicago
    {1, 44.0247f, -88.5426f},  // Oshkosh
    {16, 51.5074f, -0.1278f},  // London
};
static const size_t kPlaceCount = sizeof(kPlaces) / sizeof(kPlaces[0]);

void setUp() {}
void tearDown() {}

// ---- isValidCoord ----

void test_valid_coords_accept_ordinary_and_boundary_values() {
  TEST_ASSERT_TRUE(guestmap::isValidCoord(44.0247, -88.5426));
  TEST_ASSERT_TRUE(guestmap::isValidCoord(90.0, 180.0));
  TEST_ASSERT_TRUE(guestmap::isValidCoord(-90.0, -180.0));
  TEST_ASSERT_TRUE(guestmap::isValidCoord(0.0, 0.0));
}

void test_valid_coords_reject_out_of_range() {
  TEST_ASSERT_FALSE(guestmap::isValidCoord(95.0, 0.0));
  TEST_ASSERT_FALSE(guestmap::isValidCoord(-90.0001, 0.0));
  TEST_ASSERT_FALSE(guestmap::isValidCoord(0.0, 180.0001));
  TEST_ASSERT_FALSE(guestmap::isValidCoord(0.0, -181.0));
}

void test_valid_coords_reject_nan_and_infinity() {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const double inf = std::numeric_limits<double>::infinity();
  TEST_ASSERT_FALSE(guestmap::isValidCoord(nan, 0.0));
  TEST_ASSERT_FALSE(guestmap::isValidCoord(0.0, nan));
  TEST_ASSERT_FALSE(guestmap::isValidCoord(inf, 0.0));
  TEST_ASSERT_FALSE(guestmap::isValidCoord(0.0, -inf));
}

// ---- distanceKm ----

void test_distance_to_self_is_zero() {
  const Coord oshkosh{44.0247, -88.5426};
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 0.0, guestmap::distanceKm(oshkosh, oshkosh));
}

void test_distance_london_to_paris_is_about_344_km() {
  const Coord london{51.5074, -0.1278};
  const Coord paris{48.8566, 2.3522};
  TEST_ASSERT_DOUBLE_WITHIN(2.0, 344.0, guestmap::distanceKm(london, paris));
}

void test_distance_is_symmetric() {
  const Coord a{44.0247, -88.5426};
  const Coord b{41.8781, -87.6298};
  TEST_ASSERT_DOUBLE_WITHIN(0.0001, guestmap::distanceKm(a, b), guestmap::distanceKm(b, a));
}

void test_distance_crosses_the_date_line_the_short_way() {
  // One degree of longitude apart at the equator, across 180: about 111 km, not 40,000.
  const Coord west{0.0, 179.5};
  const Coord east{0.0, -179.5};
  TEST_ASSERT_DOUBLE_WITHIN(1.0, 111.2, guestmap::distanceKm(west, east));
}

// ---- roundCoord ----

void test_round_to_one_decimal_for_suggestions() {
  const Coord rounded = guestmap::roundCoord({44.0247, -88.5426}, 1);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 44.0, rounded.lat);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, -88.5, rounded.lon);
}

// ---- nearestPlace ----

void test_drop_in_cicero_snaps_to_cicero_not_chicago() {
  const PlaceLocation* p = guestmap::nearestPlace({41.849, -87.757}, kPlaces, kPlaceCount, guestmap::config::kMaxSnapKm);
  TEST_ASSERT_NOT_NULL(p);
  TEST_ASSERT_EQUAL_UINT32(8, p->id);
}

void test_drop_downtown_snaps_to_chicago() {
  const PlaceLocation* p = guestmap::nearestPlace({41.882, -87.628}, kPlaces, kPlaceCount, guestmap::config::kMaxSnapKm);
  TEST_ASSERT_NOT_NULL(p);
  TEST_ASSERT_EQUAL_UINT32(7, p->id);
}

void test_drop_mid_ocean_finds_no_place() {
  const PlaceLocation* p = guestmap::nearestPlace({0.0, -150.0}, kPlaces, kPlaceCount, guestmap::config::kMaxSnapKm);
  TEST_ASSERT_NULL(p);
}

void test_place_exactly_at_the_limit_counts() {
  // Oshkosh to Chicago is about 248 km; a limit just above that should reach Chicago-area places.
  const double km = guestmap::distanceKm({44.0247, -88.5426}, {41.8781, -87.6298});
  const PlaceLocation onlyChicago[] = {{7, 41.8781f, -87.6298f}};
  TEST_ASSERT_NOT_NULL(guestmap::nearestPlace({44.0247, -88.5426}, onlyChicago, 1, km + 0.01));
  TEST_ASSERT_NULL(guestmap::nearestPlace({44.0247, -88.5426}, onlyChicago, 1, km - 1.0));
}

void test_empty_place_list_finds_nothing() {
  TEST_ASSERT_NULL(guestmap::nearestPlace({44.0, -88.5}, nullptr, 0, guestmap::config::kMaxSnapKm));
}

void test_snapping_works_across_the_date_line() {
  const PlaceLocation fiji[] = {{99, -17.8f, 179.9f}};
  const PlaceLocation* p = guestmap::nearestPlace({-17.8, -179.9}, fiji, 1, 50.0);
  TEST_ASSERT_NOT_NULL(p);
  TEST_ASSERT_EQUAL_UINT32(99, p->id);
}

// Distance to the nearest place by checking all of them, to compare against.
static double nearestKmTheSlowWay(Coord point, const std::vector<PlaceLocation>& places) {
  double best = std::numeric_limits<double>::infinity();
  for (const PlaceLocation& p : places) best = std::min(best, guestmap::distanceKm(point, {p.lat, p.lon}));
  return best;
}

void test_search_agrees_with_checking_every_place() {
  std::mt19937 random(2027);  // fixed seed, so every run tests the same points
  std::uniform_real_distribution<double> lat(-90.0, 90.0);
  std::uniform_real_distribution<double> lon(-180.0, 180.0);

  std::vector<PlaceLocation> places;
  for (uint32_t id = 0; id < 5000; ++id) {
    places.push_back({id, static_cast<float>(lat(random)), static_cast<float>(lon(random))});
  }
  std::sort(places.begin(), places.end(),
            [](const PlaceLocation& a, const PlaceLocation& b) { return a.lat < b.lat; });

  const double maxKm = guestmap::config::kMaxSnapKm;
  for (int i = 0; i < 2000; ++i) {
    const Coord point{lat(random), lon(random)};
    const double expectedKm = nearestKmTheSlowWay(point, places);
    const PlaceLocation* p = guestmap::nearestPlace(point, places.data(), places.size(), maxKm);
    if (expectedKm > maxKm) {
      TEST_ASSERT_NULL(p);
    } else {
      TEST_ASSERT_NOT_NULL(p);
      TEST_ASSERT_DOUBLE_WITHIN(1e-9, expectedKm, guestmap::distanceKm(point, {p->lat, p->lon}));
    }
  }
}

void test_snapping_works_near_the_pole_from_any_longitude() {
  // About 22 km apart over the pole, on opposite sides of the world by longitude.
  const PlaceLocation nearPole[] = {{5, 89.9f, 0.0f}};
  const PlaceLocation* p = guestmap::nearestPlace({89.9, 180.0}, nearPole, 1, 50.0);
  TEST_ASSERT_NOT_NULL(p);
  TEST_ASSERT_EQUAL_UINT32(5, p->id);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_valid_coords_accept_ordinary_and_boundary_values);
  RUN_TEST(test_valid_coords_reject_out_of_range);
  RUN_TEST(test_valid_coords_reject_nan_and_infinity);
  RUN_TEST(test_distance_to_self_is_zero);
  RUN_TEST(test_distance_london_to_paris_is_about_344_km);
  RUN_TEST(test_distance_is_symmetric);
  RUN_TEST(test_distance_crosses_the_date_line_the_short_way);
  RUN_TEST(test_round_to_one_decimal_for_suggestions);
  RUN_TEST(test_drop_in_cicero_snaps_to_cicero_not_chicago);
  RUN_TEST(test_drop_downtown_snaps_to_chicago);
  RUN_TEST(test_drop_mid_ocean_finds_no_place);
  RUN_TEST(test_place_exactly_at_the_limit_counts);
  RUN_TEST(test_empty_place_list_finds_nothing);
  RUN_TEST(test_snapping_works_across_the_date_line);
  RUN_TEST(test_search_agrees_with_checking_every_place);
  RUN_TEST(test_snapping_works_near_the_pole_from_any_longitude);
  return UNITY_END();
}
