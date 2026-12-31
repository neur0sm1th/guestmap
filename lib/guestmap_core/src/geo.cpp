#include "geo.h"

#include <algorithm>
#include <cmath>

namespace guestmap {

namespace {

constexpr double kEarthRadiusKm = 6371.0;
constexpr double kPi = 3.14159265358979323846;

// For nearestPlace: larger than any real latitude gap, and allowances for rounding.
constexpr double kNoMorePlaces = 1000.0;
constexpr double kToleranceKm = 1e-6;
constexpr double kToleranceDegrees = 1e-9;

double toRadians(double degrees) { return degrees * kPi / 180.0; }
double toDegrees(double radians) { return radians * 180.0 / kPi; }

// How far a place can be from a point, in each direction, and still be within some distance.
struct Reach {
  double latDegrees;
  double lonDegrees;  // 180 means any longitude
};

Reach reachFrom(Coord point, double km) {
  const double angle = (km + kToleranceKm) / kEarthRadiusKm;
  // Lines of longitude draw together toward the poles, so the same distance spans more of them.
  const double sinLon = std::sin(angle) / std::cos(toRadians(point.lat));
  const bool anyLongitude = angle >= kPi / 2.0 || !(sinLon < 1.0) || sinLon < 0.0;
  return {toDegrees(angle), anyLongitude ? 180.0 : toDegrees(std::asin(sinLon)) + kToleranceDegrees};
}

}  // namespace

bool isValidCoord(double lat, double lon) {
  return std::isfinite(lat) && std::isfinite(lon) &&
         lat >= -90.0 && lat <= 90.0 &&
         lon >= -180.0 && lon <= 180.0;
}

double distanceKm(Coord a, Coord b) {
  const double dLat = toRadians(b.lat - a.lat);
  const double dLon = toRadians(b.lon - a.lon);
  const double sinLat = std::sin(dLat / 2.0);
  const double sinLon = std::sin(dLon / 2.0);
  const double h = sinLat * sinLat +
                   std::cos(toRadians(a.lat)) * std::cos(toRadians(b.lat)) * sinLon * sinLon;
  // Clamp guards against tiny floating-point overshoot above 1.
  return 2.0 * kEarthRadiusKm * std::asin(std::sqrt(h < 1.0 ? h : 1.0));
}

Coord roundCoord(Coord c, int decimals) {
  const double factor = std::pow(10.0, decimals);
  return {std::round(c.lat * factor) / factor, std::round(c.lon * factor) / factor};
}

const PlaceLocation* nearestPlace(Coord point, const PlaceLocation* places, size_t count, double maxKm) {
  const PlaceLocation* end = places + count;
  const PlaceLocation* north = std::lower_bound(
      places, end, point.lat, [](const PlaceLocation& place, double lat) { return place.lat < lat; });
  const PlaceLocation* south = north;  // places[..south) are still unchecked to the south

  const PlaceLocation* best = nullptr;
  double bestKm = maxKm;
  Reach reach = reachFrom(point, bestKm);
  while (north != end || south != places) {
    const double northGap = north != end ? north->lat - point.lat : kNoMorePlaces;
    const double southGap = south != places ? point.lat - (south - 1)->lat : kNoMorePlaces;

    // Latitude gaps only grow from here, so once the smaller one is out of reach,
    // everything left is too.
    if (std::min(northGap, southGap) > reach.latDegrees) break;
    const PlaceLocation* candidate = northGap <= southGap ? north++ : --south;

    // Measuring a distance is the slow part on the chip, so rule out places
    // too far east or west first.
    double lonGap = std::fabs(candidate->lon - point.lon);
    if (lonGap > 180.0) lonGap = 360.0 - lonGap;  // the short way around
    if (lonGap > reach.lonDegrees) continue;

    const double km = distanceKm(point, {candidate->lat, candidate->lon});
    if (km <= bestKm) {
      bestKm = km;
      best = candidate;
      reach = reachFrom(point, bestKm);
    }
  }
  return best;
}

}  // namespace guestmap
