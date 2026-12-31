import L from "leaflet";
import "leaflet/dist/leaflet.css";
import "./style.css";
import { ApiError, dropAt, getPlaces, whereAmI, type DroppedPlace, type Place, type View } from "./api.ts";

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

function label(place: Place): string {
  const where = [place.name, place.region || place.country].filter(Boolean).join(", ");
  const drops = place.count === 1 ? "1 drop" : `${place.count} drops`;
  return `${where}: ${drops}`;
}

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
    const places = withOwnDrops(response.places, response.view);
    recentButton.textContent = `Recent (${windowDays} days)`;
    circles.clearLayers();
    // Draw the biggest circles first so smaller neighbors (Cicero next to Chicago) stay on top and hoverable.
    places.sort((a, b) => b.count - a.count);
    for (const place of places) {
      L.circleMarker([place.lat, place.lon], {
        radius: radiusFor(place.count),
        color: "#1b1405",
        weight: 1,
        fillColor: "#f2b134",
        fillOpacity: 0.65,
      })
        .bindTooltip(label(place))
        .addTo(circles);
    }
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
      map.setView([suggestion.lat, suggestion.lon], 6);
    }
  } catch {
    // No suggestion: stay on the world view with the pin in the middle.
  }
}

void start();
