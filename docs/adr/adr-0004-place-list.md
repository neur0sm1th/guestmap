# ADR-0004 Place list

Dec 20, 2026 · @Matt Mutz

**Decision:** Guestmap's place list is generated offline from two sources: in the US, every incorporated place plus census-designated places of 1,000 people or more (Census Bureau); everywhere else, places of 5,000 people or more (GeoNames). The list is embedded in the firmware, and nearby places are merged only when the map draws them. Accepted.

## Context

PRD-0001 leaves open which gazetteer to use and what makes a place count on its own. The test cases: Oshkosh (about 65,000) should be its own place, and Cicero (about 85,000) should look like part of Chicago from afar but stand alone up close.

- A population floor alone can't tell Oshkosh from Cicero; Cicero is bigger.
- The dev map already shows the answer: at regional zoom, Cicero's circle sits inside Chicago's and reads as one place. The merge is a drawing problem, not a data problem.
- Calling a geocoding API per drop (GeoNames web services, Nominatim) would add a third-party dependency to every drop and still return the nearest place (Cicero), so the rule would live in Guestmap's code either way.
- The Census Gazetteer places file marks each place's functional status: `A` for an active government (incorporated), `S` for a census-designated place (unincorporated). It includes an interior point but no population.
- Incorporation alone keeps very small villages and drops large unincorporated places such as Metairie, LA, and Paradise, NV.

## Options considered

| Option | For | Against |
| --- | --- | --- |
| **Census status plus floor (US), GeoNames plus floor (elsewhere), merge at draw time** (chosen) | Follows how places actually govern themselves; honest counts; zoom behavior is testable TypeScript | Two sources to merge; US population needs a join |
| Population floor only (GeoNames worldwide) | One source, simplest | No floor separates Oshkosh from Cicero |
| Dominance rule in the data (fold a place into a much larger neighbor) | Matches intuition from afar | Loses Cicero up close; hard-to-explain thresholds |
| Geocoding API per drop | No list to maintain | Runtime dependency and rate limits; doesn't solve merging |

## Consequences

- A generator (`tools/gazetteer/`, on the PC, not the chip) builds the list:
  - **US:** Census Gazetteer places file. Keep every row with `FUNCSTAT` `A`; keep `S` rows (CDPs) at or above the floor, using population joined from a Census population table by `GEOID`.
  - **Elsewhere:** a GeoNames cities file, US rows excluded, at or above the floor.
  - **Starting floors: 1,000 for US CDPs, 5,000 elsewhere.** Err low: lowering a floor later only adds places, but raising it removes places that may already have drops.
  - GeoNames places that are parts of a city (neighborhoods such as Scarborough in Toronto), historical, or abandoned are left out, so drops count toward the city itself.
  - Puerto Rico comes from GeoNames, where it has its own country code, not from the Census, so it isn't listed twice.
  - CDPs with no matching population are left out, and the generator reports how many.
  - Incorporated places have no floor, so small cities like Omro, WI (about 3,600) stay their own place rather than snapping to Oshkosh.
  - The non-US floor is set by size: GeoNames' 5,000 list is about 50,000 places (roughly 1.5 MB compact), while its 1,000 list is about 150,000 places (roughly 4–4.5 MB), tight in a `default_16MB.csv` app partition of about 6.25 MB. Lowering it to 1,000 later is safe but may need a different partition layout.
- **IDs stay stable across regenerations**, since counts are keyed by them. Non-US places use the GeoNames ID; US places use the Census `GEOID` plus 1,000,000,000 so the two ranges can't collide. `docs/api/api-v1.md` needs its `id` description updated to match.
- The list is embedded in the firmware the same way as the web files (ADR-0003). The generated file records its source file names, when it was generated, the floors, and the place count, so any build can be traced.
- The chip only snaps drops to the nearest listed place; it never sees populations or status codes. Maximum snap distance stays an open question in the API doc.
- The front end merges circles that overlap on screen at the current zoom, showing the combined count under the name of the place with the most drops in the current view (Recent or All time); ties go to the place listed first. No population is stored per place. Chicago and Cicero are one circle from afar and two up close, as PRD-0001 describes.
- GeoNames data is CC-BY: the page credits GeoNames alongside OpenStreetMap. Census data is public domain.
- PRD-0001's open question on the place list is answered by this ADR.
