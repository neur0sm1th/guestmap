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

void PlaceStore::restore(uint32_t placeId, DayNumber day, uint32_t drops) {
  unmatched_[placeId].addDrops(day, drops);
}

void PlaceStore::finishRestore() {
  // One pass over the list, rather than a search of the list for each place.
  for (size_t i = 0; i < count_ && !unmatched_.empty(); ++i) {
    const auto found = unmatched_.find(locations_[i].id);
    if (found == unmatched_.end()) continue;
    counts_[i] = found->second;
    unmatched_.erase(found);
  }
}

uint32_t PlaceStore::unlistedDrops() const {
  uint32_t total = 0;
  for (const auto& entry : unmatched_) total += entry.second.allTime();
  return total;
}

void PlaceStore::forEachSaved(
    const std::function<void(uint32_t placeId, DayNumber day, uint32_t drops)>& use) const {
  const auto save = [&use](uint32_t placeId, const PlaceCounts& counts) {
    counts.forEachDay([&](DayNumber day, uint32_t drops) { use(placeId, day, drops); });
  };
  for (const auto& entry : counts_) save(locations_[entry.first].id, entry.second);
  for (const auto& entry : unmatched_) save(entry.first, entry.second);
}

}  // namespace guestmap
