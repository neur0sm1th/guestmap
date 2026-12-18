#include <unity.h>

#include "counts.h"

using guestmap::DayNumber;
using guestmap::PlaceCounts;

// An arbitrary "today": 2027-01-20 is day 20838 since the Unix epoch.
static const DayNumber kToday = 20838;

void setUp() {}
void tearDown() {}

void test_new_place_has_no_drops() {
  PlaceCounts c;
  TEST_ASSERT_EQUAL_UINT32(0, c.allTime());
  TEST_ASSERT_EQUAL_UINT32(0, c.recent(kToday, 30));
}

void test_drop_counts_toward_total_and_recent() {
  PlaceCounts c;
  c.addDrop(kToday);
  c.addDrop(kToday);
  TEST_ASSERT_EQUAL_UINT32(2, c.allTime());
  TEST_ASSERT_EQUAL_UINT32(2, c.recent(kToday, 30));
}

void test_window_includes_today_and_the_days_before_it() {
  PlaceCounts c;
  c.addDrop(kToday - 29);  // inside a 30-day window
  c.addDrop(kToday - 30);  // just outside it
  TEST_ASSERT_EQUAL_UINT32(1, c.recent(kToday, 30));
  TEST_ASSERT_EQUAL_UINT32(2, c.allTime());
}

void test_shorter_window() {
  PlaceCounts c;
  c.addDrop(kToday);
  c.addDrop(kToday - 3);
  c.addDrop(kToday - 10);
  TEST_ASSERT_EQUAL_UINT32(2, c.recent(kToday, 7));
  TEST_ASSERT_EQUAL_UINT32(3, c.recent(kToday, 30));
}

void test_recent_drops_age_out_as_days_pass() {
  PlaceCounts c;
  c.addDrop(kToday);
  TEST_ASSERT_EQUAL_UINT32(1, c.recent(kToday + 29, 30));
  TEST_ASSERT_EQUAL_UINT32(0, c.recent(kToday + 30, 30));
  TEST_ASSERT_EQUAL_UINT32(1, c.allTime());
}

void test_reused_bucket_does_not_carry_old_counts() {
  // Day d and day d + 90 share a bucket; the old count must be cleared, not added to.
  PlaceCounts c;
  c.addDrop(kToday);
  c.addDrop(kToday);
  c.addDrop(kToday + PlaceCounts::kDays);
  TEST_ASSERT_EQUAL_UINT32(1, c.recent(kToday + PlaceCounts::kDays, PlaceCounts::kDays));
  TEST_ASSERT_EQUAL_UINT32(3, c.allTime());
}

void test_long_gap_clears_everything() {
  PlaceCounts c;
  for (DayNumber d = kToday - 89; d <= kToday; ++d) c.addDrop(d);  // one drop a day for 90 days
  TEST_ASSERT_EQUAL_UINT32(90, c.recent(kToday, 90));
  c.addDrop(kToday + 500);
  TEST_ASSERT_EQUAL_UINT32(1, c.recent(kToday + 500, 90));
  TEST_ASSERT_EQUAL_UINT32(91, c.allTime());
}

void test_clock_slightly_behind_still_counts_as_recent() {
  PlaceCounts c;
  c.addDrop(kToday);
  c.addDrop(kToday - 2);  // e.g. the clock was briefly wrong
  TEST_ASSERT_EQUAL_UINT32(2, c.recent(kToday, 30));
}

void test_drop_older_than_the_buckets_counts_only_all_time() {
  PlaceCounts c;
  c.addDrop(kToday);
  c.addDrop(kToday - 200);
  TEST_ASSERT_EQUAL_UINT32(1, c.recent(kToday, 90));
  TEST_ASSERT_EQUAL_UINT32(2, c.allTime());
}

void test_window_is_clamped() {
  PlaceCounts c;
  c.addDrop(kToday);
  c.addDrop(kToday - 50);
  TEST_ASSERT_EQUAL_UINT32(1, c.recent(kToday, 0));    // treated as 1 day
  TEST_ASSERT_EQUAL_UINT32(2, c.recent(kToday, 500));  // treated as 90 days
}

void test_bucket_saturates_instead_of_wrapping() {
  PlaceCounts c;
  for (uint32_t i = 0; i < 70000; ++i) c.addDrop(kToday);
  TEST_ASSERT_EQUAL_UINT32(65535, c.recent(kToday, 1));
  TEST_ASSERT_EQUAL_UINT32(70000, c.allTime());
}

void test_day_from_unix_seconds() {
  TEST_ASSERT_EQUAL_UINT32(0, guestmap::dayFromUnixSeconds(0));
  TEST_ASSERT_EQUAL_UINT32(0, guestmap::dayFromUnixSeconds(86399));
  TEST_ASSERT_EQUAL_UINT32(1, guestmap::dayFromUnixSeconds(86400));
  TEST_ASSERT_EQUAL_UINT32(kToday, guestmap::dayFromUnixSeconds(1800403200));  // 2027-01-20 00:00 UTC
  TEST_ASSERT_EQUAL_UINT32(0, guestmap::dayFromUnixSeconds(-5));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_new_place_has_no_drops);
  RUN_TEST(test_drop_counts_toward_total_and_recent);
  RUN_TEST(test_window_includes_today_and_the_days_before_it);
  RUN_TEST(test_shorter_window);
  RUN_TEST(test_recent_drops_age_out_as_days_pass);
  RUN_TEST(test_reused_bucket_does_not_carry_old_counts);
  RUN_TEST(test_long_gap_clears_everything);
  RUN_TEST(test_clock_slightly_behind_still_counts_as_recent);
  RUN_TEST(test_drop_older_than_the_buckets_counts_only_all_time);
  RUN_TEST(test_window_is_clamped);
  RUN_TEST(test_bucket_saturates_instead_of_wrapping);
  RUN_TEST(test_day_from_unix_seconds);
  return UNITY_END();
}
