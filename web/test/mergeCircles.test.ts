import assert from "node:assert/strict";
import { test } from "node:test";
import { mergeCircles, type PlacedPlace } from "../src/mergeCircles.ts";

const at = (name: string, count: number, x: number, y = 0): PlacedPlace => ({
  place: { id: x * 1000 + y, name, region: "", country: "US", lat: 0, lon: 0, count },
  x,
  y,
});
const tenPixels = () => 10;
const summary = (circles: ReturnType<typeof mergeCircles>) => circles.map((c) => [c.place.name, c.count, c.others]);

test("circles that don't touch stay separate", () => {
  assert.deepEqual(summary(mergeCircles([at("Chicago", 9, 0), at("Cicero", 2, 21)], tenPixels)), [
    ["Chicago", 9, 0],
    ["Cicero", 2, 0],
  ]);
});

test("overlapping circles become one, named and placed for the busiest", () => {
  const [circle, ...rest] = mergeCircles([at("Cicero", 2, 0), at("Chicago", 9, 15)], tenPixels);
  assert.equal(rest.length, 0);
  assert.deepEqual([circle!.place.name, circle!.count, circle!.others, circle!.x], ["Chicago", 11, 1, 15]);
});

test("a tie goes to the place listed first", () => {
  assert.equal(mergeCircles([at("Omro", 3, 0), at("Oshkosh", 3, 5)], tenPixels)[0]!.place.name, "Omro");
});

test("a circle that grows takes in neighbors it now reaches", () => {
  // At first only A and B overlap. Together they're big enough to reach C.
  const circles = mergeCircles([at("A", 10, 0), at("B", 9, 18), at("C", 1, -15)], (count) => count);
  assert.deepEqual(summary(circles), [["A", 20, 2]]);
});

test("no drops are lost, and nothing left overlaps", () => {
  let seed = 7;
  const random = () => (seed = (seed * 48271) % 2147483647) / 2147483647;
  const radius = (count: number) => Math.min(6 + 5 * Math.sqrt(count), 40);
  const placed = Array.from({ length: 800 }, (_, i) =>
    at(`P${i}`, 1 + Math.floor(random() * 30), Math.floor(random() * 2000), Math.floor(random() * 1000)),
  );
  const circles = mergeCircles(placed, radius);

  const drops = placed.reduce((sum, p) => sum + p.place.count, 0);
  assert.equal(circles.reduce((sum, c) => sum + c.count, 0), drops);
  assert.equal(circles.reduce((sum, c) => sum + c.others + 1, 0), placed.length);
  for (const a of circles) {
    for (const b of circles) {
      if (a !== b) assert.ok(Math.hypot(a.x - b.x, a.y - b.y) >= a.radius + b.radius);
    }
  }
});

test("an empty map has no circles", () => {
  assert.deepEqual(mergeCircles([], tenPixels), []);
});
