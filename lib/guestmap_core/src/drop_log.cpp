#include "drop_log.h"

#include <cstring>
#include <vector>

namespace guestmap {

namespace {

// One record, little-endian: place ID (4 bytes), number of drops (4), day (2), checksum (2).
// Two bytes of day reach the year 2149. Day 0 holds drops too old for the recent view.
struct Record {
  uint32_t placeId;
  uint32_t drops;
  uint32_t day;
};

constexpr uint32_t kMaxDay = 0xFFFF;
constexpr size_t kChecksumOffset = DropLog::kRecordBytes - 2;
constexpr size_t kWriteBytes = DropLog::kRecordBytes * 256;

void put(uint8_t* out, uint32_t value, int bytes) {
  for (int i = 0; i < bytes; ++i) out[i] = static_cast<uint8_t>(value >> (8 * i));
}

uint32_t get(const uint8_t* in, int bytes) {
  uint32_t value = 0;
  for (int i = 0; i < bytes; ++i) value |= static_cast<uint32_t>(in[i]) << (8 * i);
  return value;
}

// CRC-16/CCITT-FALSE.
uint32_t checksum(const uint8_t* data, size_t size) {
  uint32_t crc = 0xFFFF;
  for (size_t i = 0; i < size; ++i) {
    crc ^= static_cast<uint32_t>(data[i]) << 8;
    for (int bit = 0; bit < 8; ++bit) crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) : (crc << 1);
    crc &= 0xFFFF;
  }
  return crc;
}

void encode(const Record& record, uint8_t* out) {
  put(out, record.placeId, 4);
  put(out + 4, record.drops, 4);
  put(out + 8, record.day < kMaxDay ? record.day : kMaxDay, 2);
  put(out + kChecksumOffset, checksum(out, kChecksumOffset), 2);
}

bool decode(const uint8_t* in, Record* record) {
  if (get(in + kChecksumOffset, 2) != checksum(in, kChecksumOffset)) return false;
  *record = {get(in, 4), get(in + 4, 4), get(in + 8, 2)};
  return true;
}

}  // namespace

DropLog::DropLog(DropStorage& storage, PlaceStore& store, size_t condenseAfter)
    : storage_(storage), store_(store), condenseAfter_(condenseAfter) {}

bool DropLog::load() {
  uint8_t partial[kRecordBytes];  // a record split between two chunks
  size_t held = 0;

  const bool readAll = storage_.read([&](const uint8_t* data, size_t size) {
    while (size > 0) {
      const size_t wanted = kRecordBytes - held;
      const size_t taken = size < wanted ? size : wanted;
      std::memcpy(partial + held, data, taken);
      held += taken;
      data += taken;
      size -= taken;
      if (held < kRecordBytes) return;

      held = 0;
      ++records_;
      Record record;
      if (decode(partial, &record)) {
        store_.restore(record.placeId, record.day, record.drops);
      } else {
        ++damaged_;
      }
    }
  });
  if (!readAll) return false;

  if (held > 0) ++damaged_;  // the end of the file is half a record
  needsRewrite_ = damaged_ > 0;
  store_.finishRestore();
  ready_ = true;
  return true;
}

const PlaceCounts* DropLog::record(size_t placeIndex, DayNumber day) {
  if (!ready_) return nullptr;

  // After damage, records can't be added until the file is rewritten, or they could
  // be unreadable too. Condensing a long file is only housekeeping, so if that fails,
  // carry on and try again next time.
  if (needsRewrite_) {
    if (!condense()) return nullptr;
  } else if (records_ >= 2 * condensedRecords_ + condenseAfter_) {
    condense();
  }

  uint8_t bytes[kRecordBytes];
  encode({store_.location(placeIndex).id, 1, day}, bytes);
  if (!storage_.append(bytes, sizeof(bytes))) {
    needsRewrite_ = true;  // part of it may have been written
    return nullptr;
  }
  ++records_;
  return &store_.addDrop(placeIndex, day);
}

bool DropLog::condense() {
  size_t written = 0;
  const bool replaced = storage_.replace([&](const DropStorage::Write& write) {
    std::vector<uint8_t> buffer;
    buffer.reserve(kWriteBytes);
    bool ok = true;

    store_.forEachSaved([&](uint32_t placeId, DayNumber day, uint32_t drops) {
      if (!ok) return;
      buffer.resize(buffer.size() + kRecordBytes);
      encode({placeId, drops, day}, &buffer[buffer.size() - kRecordBytes]);
      ++written;
      if (buffer.size() >= kWriteBytes) {
        ok = write(buffer.data(), buffer.size());
        buffer.clear();
      }
    });
    return ok && (buffer.empty() || write(buffer.data(), buffer.size()));
  });
  if (!replaced) return false;

  records_ = written;
  condensedRecords_ = written;
  needsRewrite_ = false;
  return true;
}

}  // namespace guestmap
