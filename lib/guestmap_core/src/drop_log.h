#pragma once

// Keeps drop counts through restarts and power cuts (ADR-0006).
//
// The log is a file of small fixed-size records, each saying "this many drops at
// this place on this day". Every drop appends one. Reading the file back rebuilds
// the counts. When the file gets long, it's condensed: rewritten with the drops
// for each place and day added together, in the same format.
//
// No Arduino or ESP32 dependencies: the file itself is behind DropStorage.

#include <cstddef>
#include <cstdint>
#include <functional>

#include "place_store.h"

namespace guestmap {

// Where the log's bytes live. Implemented on flash in src/, and in memory for tests.
class DropStorage {
 public:
  virtual ~DropStorage() = default;

  // Passes the whole log to `onChunk`, in order. A log that doesn't exist yet is
  // empty, not an error; false means there may be data that couldn't be read.
  virtual bool read(const std::function<void(const uint8_t* data, size_t size)>& onChunk) = 0;

  // Adds bytes to the end of the log. True only once they're safely stored.
  virtual bool append(const uint8_t* data, size_t size) = 0;

  // Replaces the log in one step: `writeAll` calls `write` with each piece, and if
  // anything fails (or the power goes out) the old log is still there.
  using Write = std::function<bool(const uint8_t* data, size_t size)>;
  virtual bool replace(const std::function<bool(const Write& write)>& writeAll) = 0;
};

class DropLog {
 public:
  static constexpr size_t kRecordBytes = 12;

  // Condense once this many records have been added beyond twice the condensed size.
  static constexpr size_t kCondenseAfter = 4096;

  DropLog(DropStorage& storage, PlaceStore& store, size_t condenseAfter = kCondenseAfter);

  // Rebuilds the store's counts from storage. Call once, before anything else.
  // On false, the log refuses to save, so it can't overwrite what it couldn't read.
  bool load();

  // True once load() has succeeded.
  bool ready() const { return ready_; }

  // Saves one drop, then counts it. Returns the place's updated counts, or nullptr
  // if the drop couldn't be saved, in which case it isn't counted either.
  const PlaceCounts* record(size_t placeIndex, DayNumber day);

  size_t records() const { return records_; }
  size_t damagedRecords() const { return damaged_; }  // skipped by load()

 private:
  DropStorage& storage_;
  PlaceStore& store_;
  size_t condenseAfter_;
  size_t records_ = 0;           // in the log now
  size_t condensedRecords_ = 0;  // when it was last condensed
  size_t damaged_ = 0;
  bool ready_ = false;
  bool needsRewrite_ = false;  // the log may have a damaged record

  bool condense();
};

}  // namespace guestmap
