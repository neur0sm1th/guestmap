#pragma once

// Blinks the board's color LED once for each drop that's saved.

// Call when a drop has been saved. Safe to call from the web server's task.
void visitorLightFlash();

// Call from loop(). Draws the fade, a step at a time, so nothing ever waits on it.
void visitorLightLoop();
