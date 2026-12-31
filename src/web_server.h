#pragma once

#include "drop_log.h"
#include "place_store.h"

// Starts the HTTP server on port 80 (ADR-0002). Call after wifiBegin().
// From then on the store and the log belong to the server's task; nothing else may use them.
bool webServerBegin(guestmap::PlaceStore& store, guestmap::DropLog& log);

// Call from loop(). Regularly clears visitor addresses the rate limiter no longer needs.
void webServerLoop();
