import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { buildPlaces } from "../src/gazetteer.ts";
import {
  parseAdmin1, parseCensusGazetteer, parseCensusPopulation, parseGeoNamesCities, stripLegalDescriptor,
} from "../src/sources.ts";
import { CENSUS_ID_OFFSET } from "../src/types.ts";

const fixture = (name: string) => readFileSync(new URL(`./fixtures/${name}`, import.meta.url), "utf8");

const { places, stats, unmatchedCdps } = buildPlaces({
  census: parseCensusGazetteer(fixture("census-places.txt")),
  population: parseCensusPopulation(fixture("census-pop-2020.json")),
  geonames: parseGeoNamesCities(fixture("cities.txt")),
  admin1: parseAdmin1(fixture("admin1.txt")),
});
const names = places.map((p) => p.name);

test("keeps every incorporated US place, however small", () => {
  for (const n of ["Oshkosh", "Omro", "Tinyville", "Chicago", "Cicero"]) assert.ok(names.includes(n), n);
});

test("keeps CDPs at or above the floor and drops the rest", () => {
  assert.ok(names.includes("Big Lake"));
  assert.ok(!names.includes("Small Pond"));
  assert.ok(!names.includes("Nowhere"));
  assert.equal(stats.censusCdpsMissingPopulation, 1);
  assert.deepEqual(unmatchedCdps, [{ geoid: "5599993", name: "Nowhere", state: "WI" }]);
});

test("outside the US, applies the floor and skips neighborhoods", () => {
  assert.ok(names.includes("Toronto"));
  assert.ok(!names.includes("Little Hamlet"));
  assert.ok(!names.includes("Scarborough"));
});

test("US comes only from the Census, Puerto Rico only from GeoNames", () => {
  assert.equal(places.filter((p) => p.name === "Chicago").length, 1);
  const sanJuan = places.filter((p) => p.name === "San Juan");
  assert.equal(sanJuan.length, 1);
  assert.equal(sanJuan[0].source, "geonames");
});

test("offsets Census IDs and fills region names", () => {
  const oshkosh = places.find((p) => p.name === "Oshkosh")!;
  assert.equal(oshkosh.id, CENSUS_ID_OFFSET + 5560500);
  assert.equal(oshkosh.region, "Wisconsin");
  assert.equal(places.find((p) => p.name === "Toronto")!.region, "Ontario");
  assert.ok(oshkosh.id < 2 ** 32, "fits the firmware's uint32_t");
});

test("output is sorted by ID", () => {
  const ids = places.map((p) => p.id);
  assert.deepEqual(ids, [...ids].sort((a, b) => a - b));
});

test("strips the Census legal descriptor from names", () => {
  assert.equal(stripLegalDescriptor("Oshkosh city"), "Oshkosh");
  assert.equal(stripLegalDescriptor("Cicero town"), "Cicero");
  assert.equal(stripLegalDescriptor("Juneau city and borough"), "Juneau");
  assert.equal(stripLegalDescriptor("Indianapolis city (balance)"), "Indianapolis");
  assert.equal(stripLegalDescriptor("Big Lake CDP"), "Big Lake");
});
