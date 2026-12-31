// The restore logic: nightly backups in, a drop log out. No files are touched here.
// The log's format is defined in lib/guestmap_core/src/drop_log.cpp; keep them in step.

export const RECORD_BYTES = 12;

const HOUR = 3600;
const DAY = 24 * HOUR;

// CRC-16/CCITT-FALSE, the same as the firmware's.
export function checksum(bytes) {
  let crc = 0xffff;
  for (const byte of bytes) {
    crc ^= byte << 8;
    for (let bit = 0; bit < 8; bit++) crc = crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1;
    crc &= 0xffff;
  }
  return crc;
}

// Works out how many drops each place got on each day, from backups in date order.
// The rise in a place's count from one backup to the next is that night's new drops.
//
// Returns [{ id, day, drops }], where day is days since 1970 (UTC), or 0 for drops
// from before the recent view.
export function dropsFromBackups(backups) {
  if (backups.length === 0) throw new Error("There are no backups to restore from.");

  const drops = new Map(); // "id:day" -> { id, day, drops }
  const add = (id, day, count) => {
    if (count <= 0) return;
    const key = `${id}:${day}`;
    const entry = drops.get(key) ?? { id, day, drops: 0 };
    entry.drops += count;
    drops.set(key, entry);
  };

  let before = null;
  for (const { name, data } of backups) {
    const time = Date.parse(data.all.generatedAt) / 1000;
    if (!Number.isFinite(time)) throw new Error(`${name} doesn't say when it was made.`);
    if (before && time <= before.time) throw new Error(`${name} is older than ${before.name}.`);

    // Credit new drops to the middle of the time they arrived in. For nightly backups
    // taken just after midnight UTC, that's the day that just ended.
    const since = before ? before.time : time - DAY;
    const day = Math.floor((since + time) / 2 / DAY);

    const counts = new Map(data.all.places.map((place) => [place.id, place.count]));
    if (before) {
      for (const [id, count] of before.counts) {
        const now = counts.get(id) ?? 0;
        if (now < count) {
          throw new Error(
            `Place ${id} went from ${count} drops to ${now} between ${before.name} and ${name}. ` +
              `Counts should never fall. Move the backups you don't trust to another folder and try again.`,
          );
        }
      }
      for (const [id, count] of counts) add(id, day, count - (before.counts.get(id) ?? 0));
    } else {
      // The oldest backup has no earlier one to compare with, so all it can say is
      // which drops were recent.
      const recent = new Map(data.recent.places.map((place) => [place.id, place.count]));
      for (const [id, count] of counts) {
        const recentCount = Math.min(recent.get(id) ?? 0, count);
        add(id, 0, count - recentCount);
        add(id, day, recentCount);
      }
    }
    before = { name, time, counts };
  }

  return [...drops.values()].sort((a, b) => a.day - b.day || a.id - b.id);
}

// One 12-byte record per entry: place ID, number of drops, day, checksum (little-endian).
export function encodeLog(entries) {
  const log = Buffer.alloc(entries.length * RECORD_BYTES);
  entries.forEach(({ id, day, drops }, i) => {
    const at = i * RECORD_BYTES;
    log.writeUInt32LE(id, at);
    log.writeUInt32LE(drops, at + 4);
    log.writeUInt16LE(day, at + 8);
    log.writeUInt16LE(checksum(log.subarray(at, at + 10)), at + 10);
  });
  return log;
}

// Total drops per place in a log, for checking the result against the last backup.
export function totalsFromLog(log) {
  const totals = new Map();
  for (let at = 0; at < log.length; at += RECORD_BYTES) {
    if (log.readUInt16LE(at + 10) !== checksum(log.subarray(at, at + 10))) throw new Error(`Bad record at byte ${at}.`);
    const id = log.readUInt32LE(at);
    totals.set(id, (totals.get(id) ?? 0) + log.readUInt32LE(at + 4));
  }
  return totals;
}
