#include "wifi_link.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>

#include "secrets.h"

namespace {

constexpr char kHostname[] = "guestmap";  // http://guestmap.local/
constexpr uint32_t kRetryMs = 20000;
constexpr uint32_t kStatusMs = 10000;

bool wasConnected = false;
bool mdnsStarted = false;
uint32_t lastAttemptMs = 0;
uint32_t lastStatusMs = 0;

void connect() {
  Serial.printf("Wi-Fi: joining \"%s\"...\n", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastAttemptMs = millis();
}

void printAddress() {
  Serial.printf("Open http://%s/ (signal %d dBm)\n",
                WiFi.localIP().toString().c_str(), WiFi.RSSI());
}

}  // namespace

void wifiBegin() {
  WiFi.onEvent(
      [](WiFiEvent_t, WiFiEventInfo_t info) {
        const auto reason = static_cast<wifi_err_reason_t>(info.wifi_sta_disconnected.reason);
        Serial.printf("Wi-Fi: not connected (%s)\n", WiFi.disconnectReasonName(reason));
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

  WiFi.persistent(false);  // credentials come from secrets.h, not saved flash
  WiFi.setHostname(kHostname);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // it's plugged in, so favor quick responses
  connect();
}

void wifiLoop() {
  const uint32_t now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    wasConnected = false;
    if (now - lastAttemptMs >= kRetryMs) {
      WiFi.disconnect();
      connect();
    }
    return;
  }

  // Counts as an attempt, so a dropped connection gets time to recover by itself.
  lastAttemptMs = now;

  if (!wasConnected) {
    wasConnected = true;
    if (!mdnsStarted && MDNS.begin(kHostname)) {
      MDNS.addService("http", "tcp", 80);
      mdnsStarted = true;
    }
    Serial.println("Wi-Fi: connected");
    printAddress();
    lastStatusMs = now;
  } else if (now - lastStatusMs >= kStatusMs) {
    printAddress();
    lastStatusMs = now;
  }
}
