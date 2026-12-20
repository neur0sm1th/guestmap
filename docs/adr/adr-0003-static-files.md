# ADR-0003 Static files in firmware

Dec 20, 2026 · @Matt Mutz

**Decision:** The web front end is gzipped at build time and embedded in the firmware image as a generated C++ header, so one flash deploys the page and the firmware together. Proposed.

## Context

The firmware serves the page and its static files alongside the API (ADR-0002, `docs/api/api-v1.md`). As of Dec 20, 2026, `main.cpp` doesn't serve them yet.

- A production build of `web/` (Vite) is three files: about 171 KB raw, 52 KB gzipped. Leaflet is nearly all of it. Map tiles come from OpenStreetMap, not the chip.
- The firmware image is about 286 KB, and each app partition in `default_16MB.csv` holds over 6 MB, so space isn't a constraint.
- Vite gives JS and CSS hashed file names (`index-obiYnuXJ.js`) that change whenever their content changes.
- Cloudflare caches static files in front of the chip, so the chip serves them rarely.
- Deployments are by hand, and the page and the API contract should never be out of step.

## Options considered

| Option | For | Against |
| --- | --- | --- |
| **Embed in firmware** (chosen) | One artifact to flash, roll back, or later update over the air; page and firmware can't drift; no file system to mount or check at boot | Needs a generator step; changing the page means rebuilding and reflashing the firmware |
| LittleFS partition | Standard approach; hashed names need no generator; page can change without touching firmware | Two flash steps (`upload`, `uploadfs`) that can get out of sync; file system adds a boot-time failure mode |
| PlatformIO `board_build.embed_files` | Built in, no custom script | One symbol per fixed file name, which fights Vite's hashed names; no content types or paths table |

## Consequences

- A Node script in `web/scripts/` runs after `vite build` (as part of `npm run build`). It gzips each file in `dist/` and writes `src/generated/web_assets.h`: one byte array per file, plus a table of URL path, content type, and cache policy.
- The generated header is not committed (`.gitignore`). Building the front end comes before building the firmware, and a missing header fails the firmware build with a clear message.
- The `esp_http_server` adapter serves any non-`/api/` path found in the table, always with `Content-Encoding: gzip`. `/` maps to `index.html`. Anything else gets `404 not_found`, per the API doc.
- Cache headers: hashed assets get `public, max-age=31536000, immutable`; `index.html` gets `no-cache`, so a new deploy shows up as soon as Cloudflare revalidates.
- The script prints each file's raw and gzipped size and fails above a budget (starting at 256 KB gzipped total), so growth is noticed early.
- The `native` environment doesn't need the header; serving static files is adapter code, tested on the device.
- If the page ever needs to change much more often than the firmware, revisit LittleFS.
