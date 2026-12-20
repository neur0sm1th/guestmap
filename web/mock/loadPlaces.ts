import { existsSync, readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { MOCK_PLACES, type MockPlace } from "./places.ts";

// The generated place list (ADR-0004), built by `npm run build` in tools/gazetteer.
const GENERATED = fileURLToPath(new URL("../../tools/gazetteer/out/places.json", import.meta.url));

// Uses the generated list when it exists, otherwise the 20-place sample.
// Start with $env:MOCK_SAMPLE_PLACES=1 to force the sample.
export function loadPlaces(): { places: MockPlace[]; source: string } {
  if (process.env.MOCK_SAMPLE_PLACES || !existsSync(GENERATED)) {
    return { places: MOCK_PLACES, source: "20-place sample (mock/places.ts)" };
  }
  const file = JSON.parse(readFileSync(GENERATED, "utf8")) as { places: MockPlace[] };
  const places = file.places.map(({ id, name, region, country, lat, lon }) => ({
    id, name, region, country, lat, lon,
  }));
  return { places, source: `generated list, ${places.length.toLocaleString()} places (tools/gazetteer/out/places.json)` };
}
