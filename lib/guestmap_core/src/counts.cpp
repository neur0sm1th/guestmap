#include "counts.h"

namespace guestmap {

namespace {
constexpr uint16_t kBucketMax = 0xFFFF;
}  // namespace

DayNumber dayFromUnixSeconds(int64_t unixSeconds) {
  if (unixSeconds < 0) return 0;
  return static_cast<DayNumber>(unixSeconds / 86400);
}

bool PlaceCounts::holdsDay(DayNumber day) const {
  // A bucket is valid for days from (newestDay_ - kDays + 1) through newestDay_.
  return day <= newestDay_ && newestDay_ - day < static_cast<DayNumber>(kDays);
}

void PlaceCounts::addDrop(DayNumber day) {
  if (total_ < UINT32_MAX) ++total_;

  if (day > newestDay_) {
    // Moving forward: clear the buckets for the days being skipped over,
    // which may still hold counts from kDays ago.
    const DayNumber gap = day - newestDay_;
    const DayNumber toClear = gap < static_cast<DayNumber>(kDays) ? gap : static_cast<DayNumber>(kDays);
    for (DayNumber i = 1; i <= toClear; ++i) {
      buckets_[(newestDay_ + i) % kDays] = 0;
    }
    newestDay_ = day;
  }

  if (holdsDay(day)) {
    uint16_t& bucket = buckets_[day % kDays];
    if (bucket < kBucketMax) ++bucket;
  }
}

uint32_t PlaceCounts::recent(DayNumber today, int windowDays) const {
  if (windowDays < 1) windowDays = 1;
  if (windowDays > kDays) windowDays = kDays;

  uint32_t sum = 0;
  for (int i = 0; i < windowDays; ++i) {
    if (today < static_cast<DayNumber>(i)) break;  // before day 0
    const DayNumber day = today - i;
    if (holdsDay(day)) sum += buckets_[day % kDays];
  }
  return sum;
}

}  // namespace guestmap
