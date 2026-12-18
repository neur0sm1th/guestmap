#include "geo.h"

#include <cmath>

namespace guestmap {

namespace {

constexpr double kEarthRadiusKm = 6371.0;
constexpr double kPi = 3.14159265358979323846;

double toRadians(double degrees) { return degrees * kPi / 180.0; }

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
  const PlaceLocation* best = nullptr;
  double bestKm = maxKm;
  for (size_t i = 0; i < count; ++i) {
    const double km = distanceKm(point, {places[i].lat, places[i].lon});
    if (km <= bestKm) {
      bestKm = km;
      best = &places[i];
    }
  }
  return best;
}

}  // namespace guestmap
