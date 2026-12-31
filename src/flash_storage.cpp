#include "flash_storage.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>

#include <cerrno>
#include <cstdio>

namespace {

// Named with a format version, so a future format can be told apart.
constexpr char kLogPath[] = "/littlefs/drops-v1.log";
constexpr char kTempPath[] = "/littlefs/drops-v1.tmp";

// Closing is what commits a file to flash, so its result matters as much as the write's.
bool writeAndClose(FILE* file, bool wrote) {
  const bool closed = fclose(file) == 0;
  return wrote && closed;
}

}  // namespace

bool FlashStorage::begin() {
  // Kept outside the file system, so it's known even when the file system won't open.
  Preferences settings;
  if (!settings.begin("guestmap", false)) {
    Serial.println("Storage: couldn't open the chip's settings.");
    return false;
  }
  const bool formattedBefore = settings.getBool("formatted", false);

  ready_ = LittleFS.begin(false);
  if (!ready_ && !formattedBefore) {
    Serial.println("Storage: first use, formatting (this can take a minute)...");
    ready_ = LittleFS.format() && LittleFS.begin(false);
  }
  if (ready_ && !formattedBefore) settings.putBool("formatted", true);
  settings.end();

  if (!ready_) Serial.println("Storage: couldn't open the file system. Leaving it as it is; drops are off.");
  return ready_;
}

bool FlashStorage::read(const std::function<void(const uint8_t* data, size_t size)>& onChunk) {
  if (!ready_) return false;

  errno = 0;
  FILE* file = fopen(kLogPath, "rb");
  if (file == nullptr) return errno == ENOENT;  // no log yet is fine; anything else isn't

  static uint8_t chunk[4096];
  size_t size = 0;
  while ((size = fread(chunk, 1, sizeof(chunk), file)) > 0) onChunk(chunk, size);
  const bool ok = ferror(file) == 0;
  fclose(file);
  return ok;
}

bool FlashStorage::append(const uint8_t* data, size_t size) {
  if (!ready_) return false;
  FILE* file = fopen(kLogPath, "ab");
  if (file == nullptr) return false;
  return writeAndClose(file, fwrite(data, 1, size, file) == size);
}

bool FlashStorage::replace(const std::function<bool(const Write& write)>& writeAll) {
  if (!ready_) return false;
  FILE* file = fopen(kTempPath, "wb");
  if (file == nullptr) return false;
  const bool wrote =
      writeAll([file](const uint8_t* data, size_t size) { return fwrite(data, 1, size, file) == size; });

  // LittleFS renames in one step: after a power cut, the log is either the old one or the new one.
  if (writeAndClose(file, wrote) && rename(kTempPath, kLogPath) == 0) return true;
  remove(kTempPath);
  return false;
}
