#pragma once

// Owner-tunable settings for Guestmap, in one place.
//
// Each value has a default here. To change one without editing this file,
// add a build flag in platformio.ini, for example:
//   build_flags = -DGUESTMAP_RECENT_WINDOW_DAYS=14
//
// The web mock (web/mock/mockApi.ts) mirrors these defaults; keep them in step.

#include <cstddef>
#include <cstdint>

#ifndef GUESTMAP_RECENT_WINDOW_DAYS
#define GUESTMAP_RECENT_WINDOW_DAYS 30
#endif

#ifndef GUESTMAP_MAX_SNAP_KM
#define GUESTMAP_MAX_SNAP_KM 150.0
#endif

#ifndef GUESTMAP_DROP_COOLDOWN_SECONDS
#define GUESTMAP_DROP_COOLDOWN_SECONDS 60
#endif

namespace guestmap::config {

// Length of the "recent" view, in days. Reported to the page as windowDays.
constexpr int kRecentWindowDays = GUESTMAP_RECENT_WINDOW_DAYS;

// Daily counts kept per place. Sets the longest recent window possible
// without a storage change (room for visitor-chosen windows later).
constexpr int kMaxRecentWindowDays = 90;

// A drop farther than this from every place gets 422 no_place_nearby.
constexpr double kMaxSnapKm = GUESTMAP_MAX_SNAP_KM;

// /api/whereami rounds suggestions to this many decimals (1 = about 11 km).
constexpr int kSuggestionDecimals = 1;

// Requests with a larger body get 413 before they're parsed.
constexpr std::size_t kMaxRequestBodyBytes = 256;

// One drop per visitor address per this many seconds; others get 429.
constexpr int64_t kDropCooldownSeconds = GUESTMAP_DROP_COOLDOWN_SECONDS;

// Visitor addresses the rate limiter remembers at once (bounds its memory).
constexpr std::size_t kRateLimitMaxClients = 512;

static_assert(kRecentWindowDays >= 1 && kRecentWindowDays <= kMaxRecentWindowDays,
              "GUESTMAP_RECENT_WINDOW_DAYS must be between 1 and kMaxRecentWindowDays (90)");
static_assert(kMaxSnapKm > 0.0, "GUESTMAP_MAX_SNAP_KM must be positive");
static_assert(kDropCooldownSeconds >= 0, "GUESTMAP_DROP_COOLDOWN_SECONDS can't be negative");

}  // namespace guestmap::config
