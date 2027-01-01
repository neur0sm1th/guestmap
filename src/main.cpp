#include <Arduino.h>
#include <esp_heap_caps.h>

#include "clock.h"
#include "config.h"
#include "drop_log.h"
#include "flash_storage.h"
#include "place_list.h"
#include "visitor_light.h"
#include "web_server.h"
#include "wifi_link.h"

namespace {

guestmap::PlaceStore placeStore(kPlaceLocations, kPlaceInfo, kPlaceCount);
FlashStorage storage;
guestmap::DropLog dropLog(storage, placeStore);

// Looks up a known spot and prints what it found and how long it took.
void testLookup(const char* label, guestmap::Coord point) {
  size_t index = 0;
  const uint32_t start = micros();
  const bool found = placeStore.snap(point, guestmap::config::kMaxSnapKm, &index);
  const uint32_t elapsed = micros() - start;

  if (found) {
    const auto& info = placeStore.info(index);
    Serial.printf("  %s -> %s, %s, %s", label, info.name, info.region, info.country);
  } else {
    Serial.printf("  %s -> no place nearby", label);
  }
  Serial.printf(" (%.1f ms)\n", elapsed / 1000.0);
}

void loadDrops() {
  const uint32_t start = millis();
  storage.begin();
  if (!dropLog.load()) {
    Serial.println("Drops: couldn't be loaded, so none will be accepted.");
    return;
  }

  uint32_t total = 0;
  for (const auto& entry : placeStore.counts()) total += entry.second.allTime();
  Serial.printf("Drops: %u at %u places (%u records, %u ms)\n", static_cast<unsigned>(total),
                static_cast<unsigned>(placeStore.counts().size()), static_cast<unsigned>(dropLog.records()),
                static_cast<unsigned>(millis() - start));
  if (placeStore.unlistedPlaces() > 0) {
    Serial.printf("Drops: %u more in unlisted places (%u), saved but not on the map\n",
                  static_cast<unsigned>(placeStore.unlistedDrops()),
                  static_cast<unsigned>(placeStore.unlistedPlaces()));
  }
  if (dropLog.damagedRecords() > 0) {
    Serial.printf("Drops: skipped %u damaged records\n", static_cast<unsigned>(dropLog.damagedRecords()));
  }
}

}  // namespace

void setup() {
  // Put all but the smallest allocations in PSRAM. Each visited place's counts take
  // about 200 bytes, and the chip's internal memory is needed for Wi-Fi.
  heap_caps_malloc_extmem_enable(128);

  Serial.begin(115200);
  delay(2000);  // give the serial monitor time to connect
  Serial.printf("Chip: %s rev %d, %d cores\n", ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores());
  Serial.printf("Flash: %u MB\n", static_cast<unsigned>(ESP.getFlashChipSize() / (1024 * 1024)));
  Serial.printf("PSRAM: %u MB\n", static_cast<unsigned>(ESP.getPsramSize() / (1024 * 1024)));

  Serial.printf("Places: %u\n", static_cast<unsigned>(placeStore.size()));
  testLookup("Oshkosh", {44.0247, -88.5426});
  testLookup("Cicero", {41.8490, -87.7570});
  testLookup("Tokyo", {35.6895, 139.6917});
  testLookup("Mid-Atlantic", {40.0, -40.0});
  loadDrops();

  wifiBegin();
  Serial.println(webServerBegin(placeStore, dropLog) ? "Web server: started" : "Web server: FAILED to start");
}

void loop() {
  wifiLoop();
  clockLoop();
  webServerLoop();
  visitorLightLoop();
  delay(50);
}
