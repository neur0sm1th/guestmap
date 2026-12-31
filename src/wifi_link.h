#pragma once

// Joins the Wi-Fi network named in include/secrets.h.
void wifiBegin();

// Call from loop(). Retries a lost connection and reports status over serial.
void wifiLoop();
