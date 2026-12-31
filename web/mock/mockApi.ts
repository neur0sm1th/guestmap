import type { IncomingMessage, ServerResponse } from "node:http";
import type { Plugin } from "vite";
import { loadPlaces } from "./loadPlaces.ts";
import { SEED_COUNTS, type MockPlace } from "./places.ts";

// In-memory mock of the Guestmap API (docs/api/api-v1.md), used only by `npm run dev`.
// Data resets whenever the dev server restarts.

const DAY_MS = 24 * 60 * 60 * 1000;
// Mirrors kRecentWindowDays in lib/guestmap_core/src/config.h.
// Override for testing: $env:MOCK_RECENT_WINDOW_DAYS=7; npm run dev
const RECENT_WINDOW_DAYS = Number(process.env.MOCK_RECENT_WINDOW_DAYS ?? 30);
const RECENT_WINDOW_MS = RECENT_WINDOW_DAYS * DAY_MS;
const MAX_BODY_BYTES = 256;
const MAX_SNAP_KM = 150; // open question in the contract; placeholder value
const RATE_LIMIT_MS = 3000; // short on purpose so testing is easy; the real limit is an open question

interface PlaceState {
  place: MockPlace;
  allCount: number;
  recentDrops: number[]; // timestamps (ms) of drops within the recent window
}

let places: MockPlace[] = [];
const state = new Map<number, PlaceState>();
const lastDropByIp = new Map<string, number>();

function seed(): void {
  const now = Date.now();
  const loaded = loadPlaces();
  places = loaded.places;
  console.log(`  Guestmap mock: using the ${loaded.source}`);
  for (const place of places) {
    state.set(place.id, { place, allCount: 0, recentDrops: [] });
  }
  for (const [name, country, region, all, recent] of SEED_COUNTS) {
    const place = places.find(
      (p) => p.name === name && p.country === country && (region === "" || p.region === region),
    );
    const s = place && state.get(place.id);
    if (!s) continue;
    s.allCount = all;
    for (let i = 0; i < recent; i++) {
      s.recentDrops.push(now - Math.random() * RECENT_WINDOW_MS);
    }
  }
}

function recentCount(s: PlaceState, now: number): number {
  s.recentDrops = s.recentDrops.filter((t) => now - t < RECENT_WINDOW_MS);
  return s.recentDrops.length;
}

function distanceKm(lat1: number, lon1: number, lat2: number, lon2: number): number {
  const toRad = (d: number) => (d * Math.PI) / 180;
  const dLat = toRad(lat2 - lat1);
  const dLon = toRad(lon2 - lon1);
  const a =
    Math.sin(dLat / 2) ** 2 + Math.cos(toRad(lat1)) * Math.cos(toRad(lat2)) * Math.sin(dLon / 2) ** 2;
  return 6371 * 2 * Math.asin(Math.sqrt(a));
}

function nearestPlace(lat: number, lon: number): MockPlace | null {
  let best: MockPlace | null = null;
  let bestKm = Infinity;
  for (const place of places) {
    const km = distanceKm(lat, lon, place.lat, place.lon);
    if (km < bestKm) {
      bestKm = km;
      best = place;
    }
  }
  return bestKm <= MAX_SNAP_KM ? best : null;
}

function sendJson(res: ServerResponse, status: number, body: unknown, headers: Record<string, string> = {}): void {
  res.statusCode = status;
  res.setHeader("Content-Type", "application/json; charset=utf-8");
  for (const [k, v] of Object.entries(headers)) res.setHeader(k, v);
  res.end(JSON.stringify(body));
}

function sendError(res: ServerResponse, status: number, error: string, message: string, headers: Record<string, string> = {}): void {
  sendJson(res, status, { error, message }, { "Cache-Control": "no-store", ...headers });
}

function readBody(req: IncomingMessage): Promise<string | null> {
  return new Promise((resolve, reject) => {
    let size = 0;
    const chunks: Buffer[] = [];
    let tooLarge = false;
    req.on("data", (chunk: Buffer) => {
      size += chunk.length;
      if (size > MAX_BODY_BYTES) tooLarge = true;
      else chunks.push(chunk);
    });
    req.on("end", () => resolve(tooLarge ? null : Buffer.concat(chunks).toString("utf8")));
    req.on("error", reject);
  });
}

function isValidCoord(lat: unknown, lon: unknown): lat is number {
  return (
    typeof lat === "number" && typeof lon === "number" &&
    Number.isFinite(lat) && Number.isFinite(lon) &&
    lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180
  );
}

async function handle(req: IncomingMessage, res: ServerResponse, url: URL): Promise<void> {
  const now = Date.now();

  if (req.method === "GET" && url.pathname === "/api/whereami") {
    // Real device: Cloudflare visitor location headers. Mock: a fixed spot near Oshkosh.
    // Set MOCK_NO_LOCATION=1 when starting the dev server to test the "no suggestion" path.
    const suggestion = process.env.MOCK_NO_LOCATION ? null : { lat: 44.0, lon: -88.5 };
    sendJson(res, 200, { suggestion }, { "Cache-Control": "no-store" });
    return;
  }

  if (req.method === "POST" && url.pathname === "/api/drops") {
    const body = await readBody(req);
    if (body === null) return sendError(res, 413, "body_too_large", "Request body is too large.");

    let parsed: { lat?: unknown; lon?: unknown };
    try {
      parsed = JSON.parse(body);
    } catch {
      return sendError(res, 400, "invalid_coordinates", "Body must be JSON with lat and lon.");
    }
    const { lat, lon } = parsed;
    if (!isValidCoord(lat, lon)) {
      return sendError(res, 400, "invalid_coordinates", "lat and lon must be valid decimal degrees.");
    }

    const ip = req.socket.remoteAddress ?? "unknown"; // real device: CF-Connecting-IP
    const last = lastDropByIp.get(ip);
    if (last !== undefined && now - last < RATE_LIMIT_MS) {
      const retry = Math.ceil((RATE_LIMIT_MS - (now - last)) / 1000);
      return sendError(res, 429, "rate_limited", "One drop at a time. Try again shortly.", { "Retry-After": String(retry) });
    }

    const place = nearestPlace(lat, lon as number);
    if (!place) return sendError(res, 422, "no_place_nearby", "There's no named place close enough to that spot.");

    lastDropByIp.set(ip, now);
    const s = state.get(place.id)!;
    s.allCount += 1;
    s.recentDrops.push(now);

    sendJson(res, 201, { place: { ...place, count: s.allCount, recentCount: recentCount(s, now) } }, { "Cache-Control": "no-store" });
    return;
  }

  if (req.method === "GET" && url.pathname === "/api/places") {
    const view = url.searchParams.get("view") ?? "all";
    if (view !== "all" && view !== "recent") {
      return sendError(res, 400, "unknown_view", "view must be 'all' or 'recent'.");
    }
    const places = [...state.values()]
      .map((s) => ({ ...s.place, count: view === "all" ? s.allCount : recentCount(s, now) }))
      .filter((p) => p.count > 0);
    // Real device sends public, max-age=60. The mock sends no-store so you see changes immediately.
    sendJson(res, 200, { view, windowDays: RECENT_WINDOW_DAYS, generatedAt: new Date(now).toISOString(), places }, { "Cache-Control": "public, max-age=60" });
    return;
  }

  sendError(res, 404, "not_found", "No such endpoint.");
}

export function mockApi(): Plugin {
  return {
    name: "guestmap-mock-api",
    configureServer(server) {
      seed();
      server.middlewares.use((req, res, next) => {
        const url = new URL(req.url ?? "/", "http://localhost");
        if (!url.pathname.startsWith("/api/")) return next();
        handle(req, res, url).catch((err) => {
          console.error(err);
          sendError(res, 503, "unavailable", "Mock server error.");
        });
      });
    },
  };
}
