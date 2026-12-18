#include "time_format.h"

#include <cstdio>

namespace guestmap {

std::string formatIsoUtc(int64_t unixSeconds) {
  int64_t days = unixSeconds / 86400;
  int64_t secs = unixSeconds % 86400;
  if (secs < 0) {
    secs += 86400;
    days -= 1;
  }

  // Civil date from days since 1970-01-01 (Howard Hinnant's algorithm).
  days += 719468;
  const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
  const int64_t doe = days - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int64_t year = yoe + era * 400;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  const int64_t day = doy - (153 * mp + 2) / 5 + 1;
  const int64_t month = mp < 10 ? mp + 3 : mp - 9;
  if (month <= 2) year += 1;

  // Month, day, and time parts are small, so plain ints keep the format simple.
  char buf[48];
  std::snprintf(buf, sizeof(buf), "%04lld-%02d-%02dT%02d:%02d:%02dZ", static_cast<long long>(year),
                static_cast<int>(month), static_cast<int>(day), static_cast<int>(secs / 3600),
                static_cast<int>((secs % 3600) / 60), static_cast<int>(secs % 60));
  return std::string(buf);
}

}  // namespace guestmap
