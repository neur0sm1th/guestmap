#pragma once

#include <cstdint>

// Call from loop(). Gets the time from the internet (NTP) once Wi-Fi is up,
// keeps asking until it arrives, and reports progress over serial.
void clockLoop();

// Current time in Unix seconds (UTC), or false if it isn't known yet.
bool clockNow(int64_t* unixSeconds);
