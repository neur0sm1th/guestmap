# Guestmap web front end

The page visitors see: a Leaflet map with proportional circles, a draggable pin, and a Drop here button. TypeScript, built with Vite.

## Run it locally

```powershell
cd web
npm install
npm run dev
```

Open the URL Vite prints (usually http://localhost:5173).

`npm run dev` includes a mock API (`mock/mockApi.ts`) that follows `docs/api/api-v1.md`, so the page works without the ESP32. The mock:

- uses the generated place list (`tools/gazetteer/out/places.json`) when it has been built, otherwise a 20-place sample (`mock/places.ts`); start with `$env:MOCK_SAMPLE_PLACES=1; npm run dev` to force the sample. The terminal says which one it loaded
- seeds about a dozen places with drops (by name, so the seeds work with either list)
- suggests a spot near Oshkosh from `/api/whereami`; start with `$env:MOCK_NO_LOCATION=1; npm run dev` to test the "no suggestion" path
- rate-limits drops to one every 3 seconds, snaps drops within 150 km, and answers out-of-range drops with `no_place_nearby`
- uses a 30-day recent window; start with `$env:MOCK_RECENT_WINDOW_DAYS=7; npm run dev` to try another length
- keeps data in memory, so it resets when the dev server restarts

## Build

```powershell
npm run build
```

Type-checks, writes static files to `dist/`, then gzips them into `src/generated/web_assets.h` for the firmware (ADR-0003). The ESP32 serves them from there.

Run this before building the firmware, and again whenever anything in `web/` changes. Then upload from PlatformIO as usual. The build prints each file's size and fails if the gzipped total goes over 256 KB.

## Tests

```powershell
npm test
```

Checks how overlapping circles are merged (`src/mergeCircles.ts`).
