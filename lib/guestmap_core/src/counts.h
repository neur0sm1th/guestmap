#pragma once

// Drop counting for one place: an all-time total plus daily buckets
// for the recent view. No Arduino or ESP32 dependencies.

#include <cstdint>
#include <functional>

#include "config.h"

namespace guestmap {

// Days since the Unix epoch (1970-01-01), UTC. Day boundaries are midnight UTC.
using DayNumber = uint32_t;

DayNumber dayFromUnixSeconds(int64_t unixSeconds);

class PlaceCounts {
 public:
  // Daily buckets kept: the longest recent window possible.
  static constexpr int kDays = config::kMaxRecentWindowDays;

  // Records one drop on the given day. Drops older than the bucket range
  // (for example after a large clock correction) still count toward allTime().
  void addDrop(DayNumber day) { addDrops(day, 1); }

  // Records several drops on the given day at once.
  void addDrops(DayNumber day, uint32_t drops);

  uint32_t allTime() const { return total_; }

  // Drops from `today` and the (windowDays - 1) days before it.
  // windowDays is clamped to 1..kDays.
  uint32_t recent(DayNumber today, int windowDays) const;

  // Calls `use(day, drops)` for everything counted, oldest first: day 0 for drops no
  // daily bucket holds, then each day that has any. Passing the same values to
  // addDrops on an empty PlaceCounts recreates this one.
  void forEachDay(const std::function<void(DayNumber day, uint32_t drops)>& use) const;

 private:
  uint32_t total_ = 0;
  DayNumber newestDay_ = 0;     // newest day a bucket holds
  uint16_t buckets_[kDays] = {};  // drops for day d live at index d % kDays

  bool holdsDay(DayNumber day) const;
};

}  // namespace guestmap
