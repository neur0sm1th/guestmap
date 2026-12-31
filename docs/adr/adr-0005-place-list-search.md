# ADR-0005 Place list format and search

Dec 31, 2026 · @Matt Mutz

**Decision:** The place list is compiled into the firmware as plain C++ arrays, sorted by latitude. To snap a drop, the chip starts at the drop's latitude and works outward, skipping places too far east or west, and stopping as soon as nothing left can be closer. Accepted.

## Context

ADR-0004 decided what's in the list and that it's embedded in the firmware. It left open how the list is stored and how the chip searches it.

- The list has 81,626 places. The firmware with the list is about 3.6 MB, and its partition holds 6.25 MB.
- The first version of `nearestPlace` measured the distance to every place. That's fine for the handful in the tests, but the ESP32-S3 does double-precision math in software, at about 60 microseconds per distance (measured Dec 31, 2026). Checking all 81,626 would take about 5 seconds per drop.
- The list never changes while the chip is running, so any ordering can be prepared on the PC.

## Options considered

| Option | For | Against |
| --- | --- | --- |
| **Sort by latitude, search outward** (chosen) | No extra data and little code; exact answers; near a town it checks dozens of places instead of 81,626 | Slowest far from any town, such as mid-ocean, where it still steps through several thousand |
| Check every place | Simplest | Too slow on the chip |
| Grid of map cells | Fast everywhere | An index to build and store; special cases at the poles and the date line |
| k-d tree | Fast everywhere | More code, and distances on a sphere complicate it |

## Consequences

- `npm run embed` in `tools/gazetteer/` turns `out/places.json` into `src/generated/places.inc`. `npm run build` there runs it too.
- The generated file is not committed. If it's missing, the firmware build fails with a message saying what to run.
- The arrays stay in flash and are read in place, so the list uses no RAM.
- `nearestPlace` requires a list sorted by latitude, including in tests. A test compares it with checking every place.
- A place's position in the list can change when the list is rebuilt. Saved counts must be keyed by place ID, never by position.
- The firmware looks up a few known spots at startup and prints the times. With the latitude order alone, Oshkosh took 3.8 ms and the middle of the Atlantic took 575.5 ms, because it measured about 9,400 places. Skipping places too far east or west, which is a cheap comparison, was added for that case.
