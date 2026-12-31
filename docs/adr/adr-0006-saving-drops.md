# ADR-0006 Saving drops

Dec 31, 2026 · @Matt Mutz

**Decision:** Drops are saved to a log file on the chip's flash, one small record per drop, and the counts are rebuilt from it at startup. When the log gets long, it's condensed into totals per place and day. A drop that can't be saved is refused, not counted. Accepted.

## Context

Until now, counts lived only in memory, so every restart or power cut cleared the map.

- `default_16MB.csv` sets aside about 3.4 MB for files, separate from the firmware. Uploading firmware leaves it alone.
- Flash wears out with rewriting, so saving should write little and not always in the same spot.
- Power can go out at any moment, including partway through a save.
- PRD-0001 promises that no visitor's exact location or address is stored.

## Options considered

| Option | For | Against |
| --- | --- | --- |
| **Log file on LittleFS, condensed now and then** (chosen) | Each save is tiny; LittleFS is built to survive power cuts and spreads out wear; the log is easy to rebuild from | Needs condensing code; startup reads the whole log |
| Rewrite all counts on every drop | Simplest file | More writing, and wear, as the map grows |
| Save every few minutes | Least wear | A power cut loses drops visitors were already thanked for |
| ESP32 key-value storage (NVS) | Built in | Its partition is 20 KB, too small once hundreds of places have drops |
| Send drops to a server at home | Room to spare, and a backup | The chip would no longer stand on its own |

## Consequences

- **Format:** each record is 12 bytes: place ID, number of drops, day, and a checksum. A new drop is a record of 1. A condensed log uses the same format, so there's one way to read both. The file name carries the format version (`drops-v1.log`).
- **Privacy:** the log holds place IDs, days, and counts. Nothing about the visitor is saved.
- **Save, then count.** The visitor is thanked only after the record is on flash. If saving fails, they get `503 unavailable`, and the drop doesn't use up their cooldown.
- **Condensing** writes a new file and swaps it in with one rename, so a power cut leaves either the old log or the new one. It runs about once every few thousand drops.
- **Damaged records** are found by checksum and skipped, and the log is rewritten before the next save.
- **An unreadable log is never overwritten.** If the file system or the log can't be read at startup, drops and the map answer `503` until someone looks at it. The chip formats the file system only once, on first use.
- **IDs, not positions.** Records use place IDs (ADR-0004). Drops for a place that's no longer in the list are kept in the log, in case it comes back.
- The logic is in `guestmap_core` behind a small storage interface, so power cuts and failures are tested on the PC. The flash code in `src/flash_storage.cpp` is tested on the device.
- Counts in memory, about 200 bytes per visited place, now go in PSRAM, which leaves the chip's internal memory for Wi-Fi.
- **The only copy is on the chip.** Erasing the whole flash, or losing the board, loses the drops. A regular copy kept somewhere else is worth adding before or soon after launch.

## Amendment 1: Backup and restore

Dec 31, 2026

- **Backup:** `guestmap-backup.sh` on `pi5` saves both map views from the chip to `tape` every night, and goes offsite from there. The chip no longer holds the only copy.
- **Restore:** `tools/restore/` turns those files back into a drop log, which PlatformIO uploads to the chip's file area. All-time counts come back exactly. Recent counts are worked out from the differences between nightly files.
- The backups use the public API's answers rather than the log itself, so the chip needs no extra endpoint. The cost is that drops for places no longer in the list aren't backed up.
