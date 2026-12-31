#include <Arduino.h>

#include "clock.h"
#include "config.h"
#include "place_list.h"
#include "web_server.h"
#include "wifi_link.h"

namespace {

guestmap::PlaceStore placeStore(kPlaceLocations, kPlaceInfo, kPlaceCount);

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

}  // namespace

void setup() {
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

  wifiBegin();
  Serial.println(webServerBegin(placeStore) ? "Web server: started" : "Web server: FAILED to start");
}

void loop() {
  wifiLoop();
  clockLoop();
  delay(50);
}
