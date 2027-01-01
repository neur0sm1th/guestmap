#pragma once

// The place list plus drop counts for the places that have any.
// The list itself is read-only (it will live in flash); counts are sparse,
// so memory grows with places visited, not with the size of the list.

#include <cstddef>
#include <functional>
#include <map>

#include "counts.h"
#include "geo.h"

namespace guestmap {

// Display details for a place, parallel to its PlaceLocation.
struct PlaceInfo {
  const char* name;
  const char* region;   // "" when the list has none
  const char* country;  // two-letter code
};

class PlaceStore {
 public:
  // `locations` and `info` are parallel arrays of `count` entries,
  // sorted by latitude, south to north (see nearestPlace).
  // The store keeps pointers; the arrays must outlive it.
  PlaceStore(const PlaceLocation* locations, const PlaceInfo* info, size_t count);

  size_t size() const { return count_; }
  const PlaceLocation& location(size_t index) const { return locations_[index]; }
  const PlaceInfo& info(size_t index) const { return info_[index]; }

  // Index of the place nearest `point` within maxKm, or false if none.
  bool snap(Coord point, double maxKm, size_t* index) const;

  // Records a drop and returns the place's updated counts.
  const PlaceCounts& addDrop(size_t index, DayNumber day);

  // Rebuilding counts from saved drops: call restore() for each saved entry, then
  // finishRestore() once. Entries are matched by place ID, since a place's index can
  // change when the list is regenerated.
  void restore(uint32_t placeId, DayNumber day, uint32_t drops);
  void finishRestore();

  // Calls `use` with everything restore() needs to rebuild these counts. Includes
  // drops for places that are no longer in the list, so they aren't lost.
  void forEachSaved(const std::function<void(uint32_t placeId, DayNumber day, uint32_t drops)>& use) const;

  // Places with at least one drop, keyed by index (sorted, so output is stable).
  const std::map<size_t, PlaceCounts>& counts() const { return counts_; }

  // Restored drops whose place is no longer in the list. They're kept and saved, but
  // they aren't in counts(), so anything that reports a total should mention them.
  size_t unlistedPlaces() const { return unmatched_.size(); }
  uint32_t unlistedDrops() const;

 private:
  const PlaceLocation* locations_;
  const PlaceInfo* info_;
  size_t count_;
  std::map<size_t, PlaceCounts> counts_;
  std::map<uint32_t, PlaceCounts> unmatched_;  // restored, by place ID, with no place in the list
};

}  // namespace guestmap
