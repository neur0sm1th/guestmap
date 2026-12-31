#pragma once

// Guestmap's place list (ADR-0004), stored in flash and sorted by latitude (ADR-0005).

#include <cstddef>

#include "place_store.h"

extern const std::size_t kPlaceCount;
extern const guestmap::PlaceLocation kPlaceLocations[];
extern const guestmap::PlaceInfo kPlaceInfo[];
