import assert from "node:assert/strict";
import { test } from "node:test";
import { checksum, dropsFromBackups, encodeLog, totalsFromLog } from "../src/dropLog.js";

const day = (iso) => Date.parse(`${iso}T00:00:00Z`) / 86_400_000;

function backup(generatedAt, all, recent = all) {
  const view = (counts) => ({ generatedAt, places: Object.entries(counts).map(([id, count]) => ({ id: Number(id), count })) });
  return { name: generatedAt, data: { all: view(all), recent: view(recent) } };
}

test("the checksum matches the standard check value", () => {
  assert.equal(checksum(Buffer.from("123456789")), 0x29b1);
});

test("new drops are credited to the day that ended before each nightly backup", () => {
  const drops = dropsFromBackups([
    backup("2027-01-02T01:07:00Z", { 1: 2 }),
    backup("2027-01-03T01:07:00Z", { 1: 5, 7: 1 }),
    backup("2027-01-04T01:07:00Z", { 1: 5, 7: 2 }),
  ]);
  assert.deepEqual(drops, [
    { id: 1, day: day("2027-01-01"), drops: 2 },
    { id: 1, day: day("2027-01-02"), drops: 3 },
    { id: 7, day: day("2027-01-02"), drops: 1 },
    { id: 7, day: day("2027-01-03"), drops: 1 },
  ]);
});

test("the oldest backup's older drops are kept, but not as recent", () => {
  const drops = dropsFromBackups([backup("2027-06-02T00:07:00Z", { 1: 10, 7: 4 }, { 1: 3 })]);
  assert.deepEqual(drops, [
    { id: 1, day: 0, drops: 7 },
    { id: 7, day: 0, drops: 4 },
    { id: 1, day: day("2027-06-01"), drops: 3 },
  ]);
});

test("missed nights lose nothing", () => {
  const drops = dropsFromBackups([
    backup("2027-01-02T01:07:00Z", { 1: 1 }),
    backup("2027-01-09T01:07:00Z", { 1: 9 }),
  ]);
  assert.equal(totalsFromLog(encodeLog(drops)).get(1), 9);
});

test("a falling count stops the restore", () => {
  assert.throws(
    () => dropsFromBackups([backup("2027-01-02T01:07:00Z", { 1: 5 }), backup("2027-01-03T01:07:00Z", { 1: 4 })]),
    /never fall/,
  );
});

test("no backups is an error, not an empty map", () => {
  assert.throws(() => dropsFromBackups([]), /no backups/);
});
