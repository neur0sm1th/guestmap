#pragma once

#include <cstdint>
#include <string>

namespace guestmap {

// Formats Unix seconds as ISO 8601 UTC, e.g. "2027-01-20T18:04:00Z".
// Pure arithmetic, so it behaves the same on the PC and the chip.
std::string formatIsoUtc(int64_t unixSeconds);

}  // namespace guestmap
