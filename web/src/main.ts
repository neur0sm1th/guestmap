import L from "leaflet";
import "leaflet/dist/leaflet.css";
import "./style.css";
import { ApiError, dropAt, getPlaces, whereAmI, type DroppedPlace, type Place, type View } from "./api.ts";
import { mergeCircles, type Circle } from "./mergeCircles.ts";

// ---- Map setup ----

// doubleClickZoom is off because double-click moves the pin instead (see below).
const map = L.map("map", { worldCopyJump: true, doubleClickZoom: false }).setView([20, 0], 2);

L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
  maxZoom: 18,
  attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a> contributors',
}).addTo(map);

const circles = L.layerGroup().addTo(map);

// Circle area grows with the count, so radius grows with its square root.
// The cap keeps a busy city from covering its neighbors.
function radiusFor(count: number): number {
  return Math.min(6 + 5 * Math.sqrt(count), 40);
}

function label({ place, count, others }: Circle): string {
  const where = [place.name, place.region || place.country].filter(Boolean).join(", ");
  const nearby = others === 0 ? "" : others === 1 ? " and 1 nearby place" : ` and ${others} nearby places`;
  return `${where}${nearby}: ${count} ${count === 1 ? "drop" : "drops"}`;
}

// The places on the map now. Kept so circles can be merged again when the zoom changes.
let shown: Place[] = [];

function drawCircles(): void {
  const placed = shown.map((place) => ({ place, ...pixels(place) }));
  circles.clearLayers();
  for (const circle of mergeCircles(placed, radiusFor)) {
    L.circleMarker([circle.place.lat, circle.place.lon], {
      radius: circle.radius,
      className: "drop-circle", // colors are in style.css
      weight: 1.5,
      fillOpacity: 0.7,
    })
      .bindTooltip(label(circle))
      .addTo(circles);
  }
}

function pixels(place: Place): { x: number; y: number } {
  const { x, y } = map.project([place.lat, place.lon], map.getZoom());
  return { x, y };
}

map.on("zoomend", drawCircles);

// ---- The draggable pin ----

const pinIcon = L.divIcon({
  className: "",
  html: '<div class="drop-pin"></div>',
  iconSize: [22, 22],
  iconAnchor: [11, 22],
});

const pin = L.marker([20, 0], { draggable: true, icon: pinIcon, autoPan: true, zIndexOffset: 1000 }).addTo(map);

// Double-click (or double-tap) moves the pin there and zooms in on it, which is quicker
// than dragging when the spot is far away or small. It only places the pin; dropping
// still takes the Drop here button.
const DOUBLE_CLICK_ZOOM_STEP = 2;
const DOUBLE_CLICK_MAX_ZOOM = 13; // about city level; zooming further is up to the visitor

map.on("dblclick", (e: L.LeafletMouseEvent) => {
  pin.setLatLng(e.latlng);
  const zoom = Math.max(map.getZoom(), Math.min(map.getZoom() + DOUBLE_CLICK_ZOOM_STEP, DOUBLE_CLICK_MAX_ZOOM));
  map.setView(e.latlng, zoom);
});

// ---- State and UI ----

let view: View = "all";

// This visitor's drops since the page loaded, by place ID. /api/places answers can be
// up to a minute old (they're cached), so these fill in what the answer doesn't have yet.
const ownDrops = new Map<number, DroppedPlace>();
const dropButton = document.querySelector<HTMLButtonElement>("#drop")!;
const status = document.querySelector<HTMLSpanElement>("#status")!;
const viewButtons = document.querySelectorAll<HTMLButtonElement>(".views button");
const recentButton = document.querySelector<HTMLButtonElement>('.views button[data-view="recent"]')!;

function setStatus(text: string): void {
  status.textContent = text;
}

function withOwnDrops(places: Place[], forView: View): Place[] {
  const byId = new Map(places.map((place) => [place.id, place]));
  for (const own of ownDrops.values()) {
    const count = forView === "recent" ? own.recentCount : own.count;
    if (count > (byId.get(own.id)?.count ?? 0)) byId.set(own.id, { ...own, count });
  }
  return [...byId.values()];
}

async function refresh(): Promise<void> {
  try {
    const response = await getPlaces(view);
    const { windowDays } = response;
    shown = withOwnDrops(response.places, response.view);
    recentButton.textContent = `Recent (${windowDays} days)`;
    drawCircles();
  } catch (err) {
    setStatus(err instanceof ApiError ? err.message : "Couldn't load the map data.");
  }
}

for (const button of viewButtons) {
  button.addEventListener("click", () => {
    view = button.dataset.view as View;
    for (const b of viewButtons) b.setAttribute("aria-pressed", String(b === button));
    void refresh();
  });
}

dropButton.addEventListener("click", async () => {
  const { lat, lng } = pin.getLatLng();
  dropButton.disabled = true;
  setStatus("Dropping…");
  try {
    const place = await dropAt({ lat, lon: lng });
    ownDrops.set(place.id, place);
    const where = [place.name, place.region || place.country].filter(Boolean).join(", ");
    setStatus(`Thanks! ${where} now has ${place.count} ${place.count === 1 ? "drop" : "drops"}.`);
    await refresh();
  } catch (err) {
    if (err instanceof ApiError && err.code === "rate_limited" && err.retryAfterSeconds) {
      setStatus(`${err.message} (${err.retryAfterSeconds}s)`);
    } else {
      setStatus(err instanceof ApiError ? err.message : "Something went wrong.");
    }
  } finally {
    dropButton.disabled = false;
  }
});

// ---- Start ----

async function start(): Promise<void> {
  await refresh();
  try {
    const suggestion = await whereAmI();
    if (suggestion) {
      pin.setLatLng([suggestion.lat, suggestion.lon]);
      // Open wide enough to show every drop, but no closer than the visitor's region.
      const spots = [suggestion, ...shown].map(({ lat, lon }) => L.latLng(lat, lon));
      map.fitBounds(L.latLngBounds(spots), { maxZoom: 6, padding: [40, 40] });
    }
  } catch {
    // No suggestion: stay on the world view with the pin in the middle.
  }
}

void start();
