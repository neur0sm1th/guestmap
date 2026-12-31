#include "clock.h"

#include <Arduino.h>
#include <WiFi.h>

#include <ctime>

#include "time_format.h"

namespace {

// The chip starts counting from 1970, so anything before this (2026-01-01)
// means the time hasn't arrived yet.
constexpr int64_t kEarliestPlausible = 1767225600;
constexpr uint32_t kRetryMs = 15000;
constexpr char kServer[] = "pool.ntp.org";

bool asked = false;
bool announced = false;
uint32_t lastAskedMs = 0;

// Asking again restarts the request, instead of waiting out the built-in
// client's growing delay between retries.
void ask() {
  configTime(0, 0, kServer, "time.cloudflare.com", "time.google.com");
  asked = true;
  lastAskedMs = millis();
}

// Says which half of the job is failing: finding the server, or hearing back.
void reportTrouble() {
  IPAddress address;
  if (WiFi.hostByName(kServer, address) == 1) {
    Serial.printf("Clock: no answer from %s (%s). Is NTP (UDP port 123) blocked? Asking again.\n", kServer,
                  address.toString().c_str());
  } else {
    Serial.printf("Clock: couldn't look up %s. Is DNS working on this network? Asking again.\n", kServer);
  }
}

}  // namespace

void clockLoop() {
  if (announced) return;  // from here on, the built-in client keeps the time right

  int64_t now = 0;
  if (clockNow(&now)) {
    Serial.printf("Clock: %s\n", guestmap::formatIsoUtc(now).c_str());
    announced = true;
  } else if (WiFi.status() == WL_CONNECTED) {
    if (!asked) {
      Serial.println("Clock: asking for the time...");
      ask();
    } else if (millis() - lastAskedMs >= kRetryMs) {
      reportTrouble();
      ask();
    }
  }
}

bool clockNow(int64_t* unixSeconds) {
  const int64_t now = time(nullptr);
  if (now < kEarliestPlausible) return false;
  *unixSeconds = now;
  return true;
}
