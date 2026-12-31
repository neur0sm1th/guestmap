#pragma once

// A DropStorage that lives in memory, for tests. It can be told to fail the
// way flash does: refusing to work, or losing power partway through a write.

#include <vector>

#include "drop_log.h"

namespace guestmap {

class MemoryStorage : public DropStorage {
 public:
  std::vector<uint8_t> bytes;
  bool failReads = false;
  bool failAppends = false;
  bool failReplaces = false;
  size_t tornBytes = 0;  // how much of a failed append still gets written
  int replaces = 0;

  bool read(const std::function<void(const uint8_t*, size_t)>& onChunk) override {
    if (failReads) return false;
    // An awkward chunk size on purpose, so records get split between chunks.
    for (size_t at = 0; at < bytes.size(); at += 7) {
      onChunk(&bytes[at], bytes.size() - at < 7 ? bytes.size() - at : 7);
    }
    return true;
  }

  bool append(const uint8_t* data, size_t size) override {
    if (failAppends) size = tornBytes;
    bytes.insert(bytes.end(), data, data + size);
    return !failAppends;
  }

  bool replace(const std::function<bool(const Write&)>& writeAll) override {
    std::vector<uint8_t> fresh;
    const bool ok = writeAll([&](const uint8_t* data, size_t size) {
      fresh.insert(fresh.end(), data, data + size);
      return !failReplaces;
    });
    if (!ok || failReplaces) return false;
    bytes = fresh;
    ++replaces;
    return true;
  }
};

}  // namespace guestmap
