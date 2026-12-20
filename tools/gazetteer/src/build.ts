// Builds out/places.json from the files in data/. See README.md for where to get them.

import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { buildPlaces } from "./gazetteer.ts";
import { CDP_FLOOR, EXCLUDED_FEATURE_CODES, WORLD_FLOOR } from "./rules.ts";
import {
  parseAdmin1, parseCensusGazetteer, parseCensusPopulation, parseGeoNamesCities,
} from "./sources.ts";
import type { Place } from "./types.ts";

const dataDir = process.argv[2] ?? "data";
const outDir = "out";

const files = {
  geonames: findFile(dataDir, (f) => f === "cities5000.txt"),
  admin1: findFile(dataDir, (f) => f === "admin1CodesASCII.txt"),
  census: findFile(dataDir, (f) => /Gaz_place_national\.txt$/i.test(f)),
  population: findFile(dataDir, (f) => f === "census-pop-2020.json"),
};

const read = (path: string) => readFileSync(path, "utf8");
const { places, stats, unmatchedCdps } = buildPlaces({
  census: parseCensusGazetteer(read(files.census)),
  population: parseCensusPopulation(read(files.population)),
  geonames: parseGeoNamesCities(read(files.geonames)),
  admin1: parseAdmin1(read(files.admin1)),
});

const output = {
  generated: new Date().toISOString(),
  sources: Object.fromEntries(Object.entries(files).map(([k, v]) => [k, v.split(/[\\/]/).pop()])),
  rules: { cdpFloor: CDP_FLOOR, worldFloor: WORLD_FLOOR, excludedFeatureCodes: [...EXCLUDED_FEATURE_CODES] },
  stats,
  unmatchedCdps,
  places,
};

mkdirSync(outDir, { recursive: true });
const outPath = join(outDir, "places.json");
writeFileSync(outPath, JSON.stringify(output, null, 1));

console.log(`Wrote ${outPath}`);
console.log(`  US incorporated places: ${stats.censusIncorporated.toLocaleString()}`);
console.log(`  US CDPs (${CDP_FLOOR.toLocaleString()}+): ${stats.censusCdps.toLocaleString()}`);
if (unmatchedCdps.length > 0) {
  console.log(`  ! CDPs with no population match: ${unmatchedCdps.length.toLocaleString()} (left out)`);
  console.log(`    Sample (all are listed under unmatchedCdps in ${outPath}):`);
  for (const c of sample(unmatchedCdps, 15)) console.log(`      ${c.geoid}  ${c.name}, ${c.state}`);
}
console.log(`  Elsewhere (${WORLD_FLOOR.toLocaleString()}+): ${stats.geonames.toLocaleString()}`);
console.log(`  Total: ${stats.total.toLocaleString()}`);
console.log(`  Estimated size on the chip: ${(estimateFlashBytes(places) / 1024 / 1024).toFixed(2)} MB`);

spotCheck(places, [
  ["Oshkosh", "US", "Wisconsin"],
  ["Omro", "US", "Wisconsin"],
  ["Cicero", "US", "Illinois"],
  ["Chicago", "US", "Illinois"],
  ["Toronto", "CA", "Ontario"],
]);

// The firmware's layout: PlaceLocation (12 bytes) and PlaceInfo (3 pointers, 12 bytes) per place,
// plus each name once; region and country strings are shared.
function estimateFlashBytes(list: Place[]): number {
  const shared = new Set<string>();
  let bytes = 0;
  for (const p of list) {
    bytes += 12 + 12 + Buffer.byteLength(p.name) + 1;
    shared.add(p.region);
    shared.add(p.country);
  }
  for (const s of shared) bytes += Buffer.byteLength(s) + 1;
  return bytes;
}

// Each check names one specific place (name, country, and region), since names repeat:
// there's an Oshkosh in Nebraska and a Cicero in Indiana too.
function spotCheck(list: Place[], checks: [string, string, string][]): void {
  console.log("  Spot checks:");
  for (const [name, country, region] of checks) {
    const hits = list.filter((p) => p.name === name && p.country === country && p.region === region);
    const label = `${name}, ${region}, ${country}`;
    if (hits.length === 1) console.log(`    ok      ${label}`);
    else if (hits.length === 0) console.log(`    MISSING ${label}`);
    else console.log(`    ${hits.length}x     ${label} (listed more than once)`);
  }
}

// Evenly spaced picks, so the sample spans the whole list (it's sorted by state).
function sample<T>(items: T[], count: number): T[] {
  if (items.length <= count) return items;
  const step = items.length / count;
  return Array.from({ length: count }, (_, i) => items[Math.floor(i * step)]);
}

function findFile(dir: string, match: (name: string) => boolean): string {
  if (!existsSync(dir)) fail(`No ${dir}/ folder. See README.md for the files it needs.`);
  const hit = readdirSync(dir).find(match);
  if (!hit) fail(`Missing an input file in ${dir}/. See README.md for the list.`);
  return join(dir, hit!);
}

function fail(message: string): never {
  console.error(message);
  process.exit(1);
}
