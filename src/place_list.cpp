#include "place_list.h"

#if !__has_include("generated/places.inc")
#error "The place list hasn't been embedded. Run `npm run embed` in tools/gazetteer/, then build the firmware again."
#endif

using guestmap::PlaceInfo;
using guestmap::PlaceLocation;

#include "generated/places.inc"
