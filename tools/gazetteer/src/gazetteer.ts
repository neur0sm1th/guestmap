// Combines the parsed sources into one place list under the ADR-0004 rules.

import { keepCensusPlace, keepGeoNamesPlace } from "./rules.ts";
import type { CensusPlace, GeoNamesCity } from "./sources.ts";
import { CENSUS_ID_OFFSET, type Place } from "./types.ts";

export interface Inputs {
  census: CensusPlace[];
  population: Map<string, number>;
  geonames: GeoNamesCity[];
  admin1: Map<string, string>;
}

export interface Stats {
  censusIncorporated: number;
  censusCdps: number;
  censusCdpsMissingPopulation: number;
  geonames: number;
  total: number;
}

// A CDP left out because the population file has no row for its GEOID.
export interface UnmatchedCdp {
  geoid: string;
  name: string;
  state: string;
}

export function buildPlaces(input: Inputs): {
  places: Place[];
  stats: Stats;
  unmatchedCdps: UnmatchedCdp[];
} {
  const places: Place[] = [];
  const unmatchedCdps: UnmatchedCdp[] = [];
  const stats: Stats = {
    censusIncorporated: 0, censusCdps: 0, censusCdpsMissingPopulation: 0, geonames: 0, total: 0,
  };

  // US (50 states and DC) from the Census. Puerto Rico comes from GeoNames instead,
  // where it's its own country code, so it isn't listed twice.
  for (const c of input.census) {
    if (c.usps === "PR") continue;
    const pop = input.population.get(c.geoid);
    if (c.funcstat === "S" && pop === undefined) {
      stats.censusCdpsMissingPopulation++;
      unmatchedCdps.push({ geoid: c.geoid, name: c.name, state: c.usps });
    }
    if (!keepCensusPlace(c.funcstat, pop)) continue;
    if (c.funcstat === "A") stats.censusIncorporated++;
    else stats.censusCdps++;
    places.push({
      id: CENSUS_ID_OFFSET + Number(c.geoid),
      name: c.name,
      region: input.admin1.get(`US.${c.usps}`) ?? "",
      country: "US",
      lat: c.lat,
      lon: c.lon,
      source: "census",
    });
  }

  // Everywhere else from GeoNames.
  for (const g of input.geonames) {
    if (g.country === "US") continue;
    if (!keepGeoNamesPlace(g.featureCode, g.population)) continue;
    stats.geonames++;
    places.push({
      id: g.geonameId,
      name: g.name,
      region: input.admin1.get(`${g.country}.${g.admin1}`) ?? "",
      country: g.country,
      lat: g.lat,
      lon: g.lon,
      source: "geonames",
    });
  }

  // Sorted by ID so the output is stable from run to run.
  places.sort((a, b) => a.id - b.id);
  assertUniqueIds(places);
  stats.total = places.length;
  return { places, stats, unmatchedCdps };
}

function assertUniqueIds(places: Place[]): void {
  for (let i = 1; i < places.length; i++) {
    if (places[i].id === places[i - 1].id) throw new Error(`Duplicate place ID ${places[i].id}`);
  }
}
