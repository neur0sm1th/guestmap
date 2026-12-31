// Writes out/places.json into the firmware as src/generated/places.inc (ADR-0005).

import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { toFirmwareSource, type PlaceList } from "./firmware.ts";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const inPath = join(root, "out", "places.json");
const outPath = join(root, "..", "..", "src", "generated", "places.inc");

if (!existsSync(inPath)) {
  console.error("Missing out/places.json. Run `npm run build` first (see README.md).");
  process.exit(1);
}

const list = JSON.parse(readFileSync(inPath, "utf8")) as PlaceList;
mkdirSync(dirname(outPath), { recursive: true });
writeFileSync(outPath, toFirmwareSource(list));
console.log(`Wrote src/generated/places.inc: ${list.places.length.toLocaleString()} places (list built ${list.generated})`);
