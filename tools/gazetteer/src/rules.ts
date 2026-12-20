// The ADR-0004 rules, kept in one place so they're easy to read and change.

// Unincorporated US places (Census-designated places) need at least this many people.
// Incorporated US places have no floor.
export const CDP_FLOOR = 1_000;

// Places outside the US need at least this many people.
export const WORLD_FLOOR = 5_000;

// GeoNames feature codes that aren't places a visitor would say they're from:
// sections of a city (neighborhoods), historical, abandoned, and destroyed places.
export const EXCLUDED_FEATURE_CODES = new Set(["PPLX", "PPLH", "PPLQ", "PPLW", "PPLCH"]);

// Census FUNCSTAT values: A = active government (incorporated), S = statistical (CDP).
export function keepCensusPlace(funcstat: string, population: number | undefined): boolean {
  if (funcstat === "A") return true;
  if (funcstat === "S") return (population ?? 0) >= CDP_FLOOR;
  return false; // inactive or other statuses
}

export function keepGeoNamesPlace(featureCode: string, population: number): boolean {
  return !EXCLUDED_FEATURE_CODES.has(featureCode) && population >= WORLD_FLOOR;
}
