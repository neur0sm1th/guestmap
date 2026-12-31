// Merges circles that would overlap on screen into one, so Chicago and Cicero are a single
// circle from afar and two up close (ADR-0004). No map or page dependencies, so it's tested
// on its own.

import type { Place } from "./api.ts";

// A place and where it lands on screen, in pixels, at the current zoom.
export interface PlacedPlace {
  place: Place;
  x: number;
  y: number;
}

// One circle to draw. It sits on, and is named for, its place with the most drops.
export interface Circle extends PlacedPlace {
  count: number; // all of its places together
  others: number; // how many places it holds besides the named one
  radius: number;
}

export function mergeCircles(placed: PlacedPlace[], radiusFor: (count: number) => number): Circle[] {
  // Most drops first, so the busiest place in each group is the one that names it.
  // The sort is stable, so ties go to the place listed first.
  let circles: Circle[] = [...placed]
    .sort((a, b) => b.place.count - a.place.count)
    .map((p) => ({ ...p, count: p.place.count, others: 0, radius: radiusFor(p.place.count) }));

  // A circle grows as it takes others in and may then reach new neighbors, so repeat
  // until nothing overlaps. Every extra pass has merged something, so this always ends.
  for (let before = Infinity; circles.length < before; ) {
    before = circles.length;
    circles = mergeOnce(circles, radiusFor);
  }
  return circles;
}

function mergeOnce(circles: Circle[], radiusFor: (count: number) => number): Circle[] {
  const kept: Circle[] = [];
  for (const circle of circles) {
    const host = nearestOverlapping(circle, kept);
    if (!host) {
      kept.push({ ...circle });
      continue;
    }
    host.count += circle.count;
    host.others += circle.others + 1;
    host.radius = radiusFor(host.count);
  }
  return kept;
}

function nearestOverlapping(circle: Circle, candidates: Circle[]): Circle | null {
  let nearest: Circle | null = null;
  let nearestDistance = Infinity;
  for (const other of candidates) {
    const distance = Math.hypot(circle.x - other.x, circle.y - other.y);
    if (distance < circle.radius + other.radius && distance < nearestDistance) {
      nearest = other;
      nearestDistance = distance;
    }
  }
  return nearest;
}
