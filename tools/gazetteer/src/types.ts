// One place in the generated list.
export interface Place {
  id: number; // GeoNames ID, or CENSUS_ID_OFFSET + Census GEOID (ADR-0004)
  name: string;
  region: string; // state or province name; "" when unknown
  country: string; // two-letter code
  lat: number;
  lon: number;
  source: "census" | "geonames";
}

// Census IDs are offset so they can't collide with GeoNames IDs.
// The largest GEOID (about 7,300,000) plus this still fits the firmware's uint32_t.
export const CENSUS_ID_OFFSET = 1_000_000_000;
