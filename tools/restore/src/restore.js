// Builds data/drops-v1.log from a folder of nightly backups. See README.md.

import { mkdirSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { dropsFromBackups, encodeLog, totalsFromLog } from "./dropLog.js";

const folder = process.argv[2];
const outPath = join(dirname(fileURLToPath(import.meta.url)), "..", "..", "..", "data", "drops-v1.log");

try {
  if (!folder) throw new Error("Say where the backups are, for example: npm run restore -- \\\\tape\\datalab\\guestmap");

  // Skips the "-lower" copies, which the backup script sets aside when counts fall.
  const names = readdirSync(folder).filter((name) => /^guestmap-\d{8}\.json$/.test(name)).sort();
  const backups = names.map((name) => ({ name, data: JSON.parse(readFileSync(join(folder, name), "utf8")) }));
  const log = encodeLog(dropsFromBackups(backups));

  // The log must add up to exactly what the newest backup says.
  const places = backups.at(-1).data.all.places;
  const totals = totalsFromLog(log);
  if (totals.size !== places.length || places.some((place) => totals.get(place.id) !== place.count)) {
    throw new Error("The rebuilt log doesn't match the newest backup, so nothing was written.");
  }

  mkdirSync(dirname(outPath), { recursive: true });
  writeFileSync(outPath, log);

  const total = places.reduce((sum, place) => sum + place.count, 0);
  console.log(`Read ${names.length} backup(s), ${names[0]} to ${names.at(-1)}`);
  console.log(`Wrote data/drops-v1.log: ${total} drops at ${places.length} places`);
  const biggest = [...places].sort((a, b) => b.count - a.count).slice(0, 10);
  for (const place of biggest) {
    console.log(`  ${String(place.count).padStart(6)}  ${[place.name, place.region, place.country].filter(Boolean).join(", ")}`);
  }
  if (places.length > biggest.length) console.log(`          and ${places.length - biggest.length} more`);
} catch (error) {
  console.error(`restore: ${error.message}`);
  process.exit(1);
}
