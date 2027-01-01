# Guestmap API contract

Dec 18, 2026 · @Matt Mutz

Version 1 of the HTTP API between the Guestmap page and the ESP32. The front end, the PC stand-in server, and the firmware all build against this contract.

## Conventions

- **Paths:** every endpoint lives under `/api/`. The page and its static files live outside it, so Cloudflare can cache static files and leave the API to its own rules.
- **Format:** JSON in UTF-8, field names in camelCase. Timestamps are ISO 8601 in UTC.
- **Coordinates:** decimal degrees (WGS 84). Latitude runs from -90 to 90, longitude from -180 to 180.
- **Privacy:** the visitor’s exact click is never stored or returned. A drop is reduced to its place, and every coordinate the API returns belongs to a place or a rounded suggestion.
- **Visitor identity:** the device reads Cloudflare’s `CF-Connecting-IP` header only for rate limiting. It holds those addresses in memory briefly and never writes them to flash.

## Endpoints

### GET /api/whereami

Suggests a starting point for the map, from Cloudflare’s visitor location headers. Coordinates are rounded to one decimal place (about 11 km). Nothing is logged or stored.

```json
{ "suggestion": { "lat": 44.0, "lon": -88.5 } }
```

When Cloudflare supplies no location, `suggestion` is `null`, and the page opens on a world view.

### POST /api/drops

Records one drop. The device snaps it to the nearest named place and adds one to that place’s count.

Request:

```json
{ "lat": 44.0247, "lon": -88.5426 }
```

Response `201 Created`, with the place as it now stands (counts for both views):

```json
{ "place": { "id": 5263045, "name": "Oshkosh", "region": "Wisconsin", "country": "US", "lat": 44.0247, "lon": -88.5426, "count": 12, "recentCount": 3 } }
```

Failures: `400` invalid coordinates, `413` body too large, `422` no place within reach (for example, mid-ocean), `429` rate limited, `503` device busy or storage unavailable.

### GET /api/places?view=all|recent

Returns every place with at least one drop in the chosen view. `view` defaults to `all`. `recent` counts drops within the recent window. The response reports the window’s length as windowDays (30 by default, set on the device), so the page never assumes it.

```json
{
  "view": "recent",
  "windowDays": 30,
  "generatedAt": "2027-01-20T18:04:00Z",
  "places": [
    { "id": 5263045, "name": "Oshkosh", "region": "Wisconsin", "country": "US", "lat": 44.0247, "lon": -88.5426, "count": 3 }
  ]
}
```

Failures: `400` unknown view, `503` device busy.

## Place object and errors

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | integer | The place’s ID in the place list: its GeoNames ID, or for U.S. places, 1,000,000,000 plus its Census GEOID |
| `name` | string | Place name, such as “Oshkosh” |
| `region` | string | State or province; empty when the list has none |
| `country` | string | Two-letter country code |
| `lat`, `lon` | number | The place’s own coordinates, never the visitor’s |
| `count` | integer | Drops in the requested view (`all` or `recent`) |
| `recentCount` | integer | Drops within the recent window; only in the `POST /api/drops` response, where `count` is the all-time total |

Every error uses one shape, with a stable `error` code for the page to act on and a human-readable `message`:

```json
{ "error": "rate_limited", "message": "One drop at a time. Try again in a few minutes." }
```

Codes: `invalid_coordinates`, `body_too_large`, `no_place_nearby`, `rate_limited`, `unknown_view`, `not_found` (404, for an unknown path or method), `unavailable`.

## Caching and limits

| Endpoint | Cache-Control | Why |
| --- | --- | --- |
| `GET /api/whereami` | `no-store` | Differs per visitor |
| `POST /api/drops` | `no-store` | Changes data |
| `GET /api/places` | `public, max-age=60` | Same for everyone; a minute-old map is fine, and caching shields the chip from bursts |

- **Request bodies** are capped at 256 bytes, and anything larger gets `413` before it’s parsed.
- **Rate limit on drops:** one drop per visitor address per 60 seconds by default (GUESTMAP\_DROP\_COOLDOWN\_SECONDS on the device). Drops that fail don’t start the cooldown. A refused drop gets `429` with a `Retry-After` header in seconds. Cloudflare rules add a second, coarser limit in front.
- **Timeouts:** the device closes any connection that hasn’t sent a complete request within a few seconds.
- **Cloudflare must pass these through.** The cache rule for `/api/places` has **Browser TTL** set to **Respect origin TTL**. Without it, Cloudflare told browsers to keep the list for 4 hours (`max-age=14400`), and returning visitors didn't see new pins (found Jan 1, 2027).

## Open questions and later additions

**Open questions**

- Whether 60 seconds is the right cooldown once real traffic arrives.
- Maximum snap distance before `422 no_place_nearby`.
- Whether `GET /api/places` needs paging once there are thousands of places.
- Exact request timeout on the device.

**Later additions**

- `GET /api/export`: a full data dump for the nightly backup from `pi5`.
- A way to correct an inflated circle (admin only).
- Live chip vitals for the page (uptime, memory, requests served).
- Visitor-chosen recent windows (for example, 7, 30, or 90 days) through a `days` parameter. The device keeps daily counts for up to 90 days from the start, so this needs no storage change.
