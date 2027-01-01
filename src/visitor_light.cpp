#include "visitor_light.h"

#include <Arduino.h>

#include <atomic>

namespace {

constexpr int kLedPin = 48;  // the color LED on this board; some others use 38

// Hot pink, like the pin on the map. Kept well under the LED's full 255, which is harsh.
constexpr float kRed = 96;
constexpr float kGreen = 16;
constexpr float kBlue = 50;

constexpr uint32_t kFadeMs = 1500;
constexpr uint32_t kGapMs = 400;  // dark time, so drops close together are separate blinks
constexpr int kMaxWaiting = 10;   // a busy minute shouldn't keep blinking long afterward

std::atomic<int> waiting{0};

void setLed(float level) {
  const auto red = static_cast<uint8_t>(kRed * level);
  const auto green = static_cast<uint8_t>(kGreen * level);
  const auto blue = static_cast<uint8_t>(kBlue * level);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  rgbLedWrite(kLedPin, red, green, blue);
#else
  neopixelWrite(kLedPin, red, green, blue);  // its name before version 3 of the Arduino core
#endif
}

}  // namespace

void visitorLightFlash() {
  if (waiting < kMaxWaiting) ++waiting;
}

void visitorLightLoop() {
  static bool fading = false;
  static uint32_t startMs = 0;

  if (!fading) {
    if (waiting == 0) return;
    --waiting;
    fading = true;
    startMs = millis();
  }

  const uint32_t elapsed = millis() - startMs;
  if (elapsed >= kFadeMs + kGapMs) {
    fading = false;
    return;
  }

  // Full brightness at once, then a fade. Squaring it makes the end look gradual to the eye.
  const float left = elapsed < kFadeMs ? 1.0f - static_cast<float>(elapsed) / kFadeMs : 0.0f;
  setLed(left * left);
}
