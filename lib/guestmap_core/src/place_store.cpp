#include "place_store.h"

namespace guestmap {

PlaceStore::PlaceStore(const PlaceLocation* locations, const PlaceInfo* info, size_t count)
    : locations_(locations), info_(info), count_(count) {}

bool PlaceStore::snap(Coord point, double maxKm, size_t* index) const {
  const PlaceLocation* nearest = nearestPlace(point, locations_, count_, maxKm);
  if (nearest == nullptr) return false;
  *index = static_cast<size_t>(nearest - locations_);
  return true;
}

const PlaceCounts& PlaceStore::addDrop(size_t index, DayNumber day) {
  PlaceCounts& counts = counts_[index];
  counts.addDrop(day);
  return counts;
}

}  // namespace guestmap
