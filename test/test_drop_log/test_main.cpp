#include <unity.h>

#include "drop_log.h"
#include "../memory_storage.h"

using namespace guestmap;

static const PlaceLocation kLocations[] = {
    {8, 41.8456f, -87.7539f},
    {7, 41.8781f, -87.6298f},
    {1, 44.0247f, -88.5426f},
};
static const PlaceInfo kInfo[] = {
    {"Cicero", "Illinois", "US"},
    {"Chicago", "Illinois", "US"},
    {"Oshkosh", "Wisconsin", "US"},
};
static const size_t kCicero = 0;
static const size_t kChicago = 1;
static const size_t kOshkosh = 2;
static const DayNumber kToday = 20818;

// The chip as it runs between two restarts: fresh memory over the same storage.
struct Chip {
  PlaceStore store;
  DropLog log;
  bool loaded;

  explicit Chip(DropStorage& storage, size_t condenseAfter = DropLog::kCondenseAfter)
      : store(kLocations, kInfo, 3), log(storage, store, condenseAfter), loaded(log.load()) {}

  uint32_t allTime(size_t index) const {
    const auto found = store.counts().find(index);
    return found == store.counts().end() ? 0 : found->second.allTime();
  }
  uint32_t recent(size_t index, DayNumber today, int days) const {
    const auto found = store.counts().find(index);
    return found == store.counts().end() ? 0 : found->second.recent(today, days);
  }
};

void setUp() {}
void tearDown() {}

void test_first_start_is_empty_and_ready() {
  MemoryStorage storage;
  Chip chip(storage);
  TEST_ASSERT_TRUE(chip.loaded);
  TEST_ASSERT_TRUE(chip.log.ready());
  TEST_ASSERT_EQUAL_size_t(0, chip.store.counts().size());
}

void test_drops_survive_a_restart() {
  MemoryStorage storage;
  {
    Chip chip(storage);
    chip.log.record(kOshkosh, kToday - 40);
    chip.log.record(kOshkosh, kToday);
    TEST_ASSERT_EQUAL_UINT32(1, chip.log.record(kChicago, kToday)->allTime());
  }
  Chip chip(storage);
  TEST_ASSERT_EQUAL_UINT32(2, chip.allTime(kOshkosh));
  TEST_ASSERT_EQUAL_UINT32(1, chip.recent(kOshkosh, kToday, 30));
  TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kChicago));
  TEST_ASSERT_EQUAL_UINT32(0, chip.allTime(kCicero));
}

void test_a_drop_that_cannot_be_saved_is_not_counted() {
  MemoryStorage storage;
  Chip chip(storage);
  chip.log.record(kOshkosh, kToday);
  storage.failAppends = true;
  TEST_ASSERT_NULL(chip.log.record(kOshkosh, kToday));
  TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kOshkosh));
}

void test_power_cut_at_any_point_in_a_save_loses_only_that_drop() {
  for (size_t torn = 0; torn < DropLog::kRecordBytes; ++torn) {
    MemoryStorage storage;
    {
      Chip chip(storage);
      chip.log.record(kOshkosh, kToday);
      chip.log.record(kChicago, kToday);
      storage.failAppends = true;
      storage.tornBytes = torn;
      chip.log.record(kChicago, kToday);
    }
    storage.failAppends = false;
    {
      Chip chip(storage);
      TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kOshkosh));
      TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kChicago));
      TEST_ASSERT_NOT_NULL(chip.log.record(kCicero, kToday));  // saving still works
    }
    Chip chip(storage);
    TEST_ASSERT_EQUAL_size_t(0, chip.log.damagedRecords());
    TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kOshkosh));
    TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kChicago));
    TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kCicero));
  }
}

void test_saving_works_again_after_a_failure_without_a_restart() {
  MemoryStorage storage;
  Chip chip(storage);
  chip.log.record(kOshkosh, kToday);
  storage.failAppends = true;
  storage.tornBytes = 5;
  chip.log.record(kOshkosh, kToday);
  storage.failAppends = false;
  TEST_ASSERT_NOT_NULL(chip.log.record(kChicago, kToday));

  Chip restarted(storage);
  TEST_ASSERT_EQUAL_UINT32(1, restarted.allTime(kOshkosh));
  TEST_ASSERT_EQUAL_UINT32(1, restarted.allTime(kChicago));
}

void test_one_damaged_record_does_not_spoil_the_rest() {
  MemoryStorage storage;
  {
    Chip chip(storage);
    chip.log.record(kOshkosh, kToday);
    chip.log.record(kChicago, kToday);
    chip.log.record(kCicero, kToday);
  }
  storage.bytes[DropLog::kRecordBytes + 4] ^= 0x40;  // in Chicago's record
  Chip chip(storage);
  TEST_ASSERT_EQUAL_size_t(1, chip.log.damagedRecords());
  TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kOshkosh));
  TEST_ASSERT_EQUAL_UINT32(0, chip.allTime(kChicago));
  TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kCicero));
}

void test_condensing_keeps_every_count_and_shrinks_the_log() {
  MemoryStorage storage;
  {
    Chip chip(storage, 50);
    for (int i = 0; i < 500; ++i) chip.log.record(i % 3, kToday - 200 + i / 3);
    TEST_ASSERT_GREATER_THAN(0, storage.replaces);
    TEST_ASSERT_LESS_THAN(500, storage.bytes.size() / DropLog::kRecordBytes);
  }
  // The same drops, never condensed or restarted.
  MemoryStorage plain;
  Chip expected(plain);
  for (int i = 0; i < 500; ++i) expected.log.record(i % 3, kToday - 200 + i / 3);

  Chip chip(storage);
  for (size_t place = 0; place < 3; ++place) {
    TEST_ASSERT_EQUAL_UINT32(expected.allTime(place), chip.allTime(place));
    for (int days = 1; days <= config::kMaxRecentWindowDays; ++days) {
      TEST_ASSERT_EQUAL_UINT32(expected.recent(place, kToday, days), chip.recent(place, kToday, days));
    }
  }
}

void test_failed_condensing_loses_nothing_and_keeps_saving() {
  MemoryStorage storage;
  {
    Chip chip(storage, 5);
    storage.failReplaces = true;
    for (int i = 0; i < 20; ++i) TEST_ASSERT_NOT_NULL(chip.log.record(kOshkosh, kToday));
  }
  Chip chip(storage);
  TEST_ASSERT_EQUAL_UINT32(20, chip.allTime(kOshkosh));
}

void test_unreadable_storage_is_never_written_over() {
  MemoryStorage storage;
  {
    Chip chip(storage);
    chip.log.record(kOshkosh, kToday);
  }
  const auto before = storage.bytes;
  storage.failReads = true;
  {
    Chip chip(storage);
    TEST_ASSERT_FALSE(chip.loaded);
    TEST_ASSERT_NULL(chip.log.record(kOshkosh, kToday));
  }
  TEST_ASSERT_TRUE(before == storage.bytes);
}

void test_drops_for_a_place_missing_from_the_list_are_kept() {
  MemoryStorage storage;
  {
    Chip chip(storage);
    for (int i = 0; i < 3; ++i) chip.log.record(kOshkosh, kToday);
  }
  {
    // A list without Oshkosh, condensing right away.
    PlaceStore store(kLocations, kInfo, 2);
    DropLog log(storage, store, 1);
    TEST_ASSERT_TRUE(log.load());
    TEST_ASSERT_EQUAL_size_t(0, store.counts().size());
    TEST_ASSERT_NOT_NULL(log.record(kChicago, kToday));
    TEST_ASSERT_EQUAL_INT(1, storage.replaces);
  }
  Chip chip(storage);  // Oshkosh is back
  TEST_ASSERT_EQUAL_UINT32(3, chip.allTime(kOshkosh));
  TEST_ASSERT_EQUAL_UINT32(1, chip.allTime(kChicago));
}

void test_unlisted_drops_are_counted_apart() {
  MemoryStorage storage;
  {
    Chip chip(storage);
    for (int i = 0; i < 3; ++i) chip.log.record(kOshkosh, kToday);
    chip.log.record(kChicago, kToday);
    TEST_ASSERT_EQUAL_UINT32(0, chip.store.unlistedDrops());
    TEST_ASSERT_EQUAL_size_t(0, chip.store.unlistedPlaces());
  }
  {
    PlaceStore store(kLocations, kInfo, 2);  // a list without Oshkosh
    DropLog log(storage, store);
    TEST_ASSERT_TRUE(log.load());
    TEST_ASSERT_EQUAL_size_t(1, store.counts().size());
    TEST_ASSERT_EQUAL_UINT32(3, store.unlistedDrops());
    TEST_ASSERT_EQUAL_size_t(1, store.unlistedPlaces());
  }
  Chip chip(storage);  // Oshkosh is back in the list, and so are its drops
  TEST_ASSERT_EQUAL_UINT32(3, chip.allTime(kOshkosh));
  TEST_ASSERT_EQUAL_UINT32(0, chip.store.unlistedDrops());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_start_is_empty_and_ready);
  RUN_TEST(test_drops_survive_a_restart);
  RUN_TEST(test_a_drop_that_cannot_be_saved_is_not_counted);
  RUN_TEST(test_power_cut_at_any_point_in_a_save_loses_only_that_drop);
  RUN_TEST(test_saving_works_again_after_a_failure_without_a_restart);
  RUN_TEST(test_one_damaged_record_does_not_spoil_the_rest);
  RUN_TEST(test_condensing_keeps_every_count_and_shrinks_the_log);
  RUN_TEST(test_failed_condensing_loses_nothing_and_keeps_saving);
  RUN_TEST(test_unreadable_storage_is_never_written_over);
  RUN_TEST(test_drops_for_a_place_missing_from_the_list_are_kept);
  RUN_TEST(test_unlisted_drops_are_counted_apart);
  return UNITY_END();
}
