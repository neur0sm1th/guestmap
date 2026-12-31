#pragma once

// Geographic helpers for Guestmap: coordinate validation, distance,
// rounding for location suggestions, and snapping a drop to the nearest place.
// No Arduino or ESP32 dependencies, so it builds and tests on the PC too.

#include <cstddef>
#include <cstdint>

namespace guestmap {

struct Coord {
  double lat;
  double lon;
};

// A place's identity and position, as stored in the place list.
// Floats keep the list compact on the chip (about 1 m precision is plenty).
struct PlaceLocation {
  uint32_t id;
  float lat;
  float lon;
};

// True when lat is within [-90, 90], lon within [-180, 180], and both are finite.
bool isValidCoord(double lat, double lon);

// Great-circle distance in kilometers (haversine, mean Earth radius 6371 km).
double distanceKm(Coord a, Coord b);

// Rounds both coordinates to the given number of decimal places.
// Used for /api/whereami, which rounds suggestions to 1 decimal (about 11 km).
Coord roundCoord(Coord c, int decimals);

// The place closest to `point`, or nullptr if none is within `maxKm`
// (or the list is empty). `places` must be sorted by latitude, south to north:
// the search starts at the point's latitude and works outward, so it only
// checks a narrow band of the list (ADR-0005).
const PlaceLocation* nearestPlace(Coord point, const PlaceLocation* places, size_t count, double maxKm);

}  // namespace guestmap
