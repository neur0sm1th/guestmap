#pragma once

#include "drop_log.h"

// Keeps the drop log in a file on the chip's flash (ADR-0006), in the partition
// default_16MB.csv sets aside for files. Uploading firmware doesn't touch it.
class FlashStorage : public guestmap::DropStorage {
 public:
  // Gets the file system ready, formatting it the first time only. If it can't be
  // opened later on, it's left alone, so nothing that might be recovered is erased.
  bool begin();

  bool read(const std::function<void(const uint8_t* data, size_t size)>& onChunk) override;
  bool append(const uint8_t* data, size_t size) override;
  bool replace(const std::function<bool(const Write& write)>& writeAll) override;

 private:
  bool ready_ = false;
};
