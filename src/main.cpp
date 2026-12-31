#include <Arduino.h>

#include "api.h"
#include "web_server.h"
#include "wifi_link.h"

void setup() {
  Serial.begin(115200);
  delay(2000);  // give the serial monitor time to connect
  Serial.printf("Chip: %s rev %d, %d cores\n", ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores());
  Serial.printf("Flash: %u MB\n", ESP.getFlashChipSize() / (1024 * 1024));
  Serial.printf("PSRAM: %u MB\n", ESP.getPsramSize() / (1024 * 1024));

  wifiBegin();
  Serial.println(webServerBegin() ? "Web server: started" : "Web server: FAILED to start");
}

void loop() {
  wifiLoop();
  delay(50);
}
