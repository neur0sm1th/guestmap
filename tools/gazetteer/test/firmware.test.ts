import assert from "node:assert/strict";
import { test } from "node:test";
import { quote, toFirmwareSource } from "../src/firmware.ts";
import type { Place } from "../src/types.ts";

const place = (id: number, name: string, lat: number, lon: number): Place => ({
  id, name, region: "", country: "US", lat, lon, source: "census",
});

const list = (places: Place[]) => ({
  generated: "2027-01-01T00:00:00.000Z",
  sources: { geonames: "cities5000.txt" },
  rules: { cdpFloor: 1000, worldFloor: 5000 },
  places,
});

test("places are sorted south to north, with locations and names in the same order", () => {
  const source = toFirmwareSource(list([
    place(3, "Oshkosh", 44.0228, -88.5617), place(1, "Quito", -0.22985, -78.52495), place(2, "Cicero", 41.8445, -87.7593),
  ]));
  assert.match(source, /kPlaceCount = 3;/);
  assert.deepEqual([...source.matchAll(/^\{(\d+)u,/gm)].map((m) => m[1]), ["1", "2", "3"]);
  assert.deepEqual([...source.matchAll(/^\{"([^"]+)"/gm)].map((m) => m[1]), ["Quito", "Cicero", "Oshkosh"]);
});

test("whole-number coordinates are still valid C++ floats", () => {
  assert.match(toFirmwareSource(list([place(1, "Null Island", 0, -10)])), /\{1u,0\.0f,-10\.0f\},/);
});

test("quotes and backslashes in names are escaped, and accents are kept", () => {
  assert.equal(quote('a"b\\c'), '"a\\"b\\\\c"');
  assert.equal(quote("São Paulo"), '"São Paulo"');
});
