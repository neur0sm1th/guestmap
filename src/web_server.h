#pragma once

#include "place_store.h"

// Starts the HTTP server on port 80 (ADR-0002). Call after wifiBegin().
// From then on the store belongs to the server's task; nothing else may use it.
bool webServerBegin(guestmap::PlaceStore& store);
