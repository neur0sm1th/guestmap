# Guestmap

A guestbook in map form, served by a microcontroller on a shelf in Oshkosh, Wisconsin.

**Try it: [guestmap.matt365.net](https://guestmap.matt365.net)**

![A world map with purple circles and a hot pink pin in Wisconsin](web/public/preview.png)

Visitors drop a pin to say "I was here." Each drop snaps to the nearest named place and grows that place's circle. There are no accounts, no cookies, and no messages, and the only thing saved about a drop is its place and its day.

## How it works

```
visitor  ->  Cloudflare  ->  tunnel on a Raspberry Pi  ->  ESP32-S3
```

One ESP32-S3 with 16 MB of flash and 8 MB of PSRAM does all of this:

- **Serves the website.** The front end is TypeScript and Leaflet, compressed and compiled into the firmware. Map tiles come from OpenStreetMap.
- **Knows 81,626 places.** The list is compiled into the firmware too, about 2.7 MB of it. Finding the nearest town takes less than a millisecond. Finding out that you're in the middle of the Atlantic takes about 25.
- **Remembers every drop.** Each one goes into a log on the chip's flash before the visitor is thanked, so a power cut doesn't clear the map.

The reasoning behind each of these is written up in [`docs/adr`](docs/adr). The short version of the whole idea is in [`docs/prd`](docs/prd), and the API is in [`docs/api`](docs/api/api-v1.md).

## The gazetteer

Guestmap needs a list of named places, so that a pin dropped anywhere can become "Oshkosh, Wisconsin." No single rule works for the whole world, so [`tools/gazetteer`](tools/gazetteer) builds the list from Census Bureau data for the U.S. and GeoNames for everywhere else:

| Where | What counts as a place | Places |
| --- | --- | --- |
| United States | Every incorporated city, village, and town, no matter how small | 19,468 |
| United States | Unincorporated communities of 1,000 people or more | 5,137 |
| Everywhere else | Places of 5,000 people or more | 57,021 |

In the U.S., the list goes by whether a place governs itself, because population alone gets it wrong. Omro, Wisconsin, has only about 3,600 people, but it's clearly its own town, and a cutoff would have folded it into Oshkosh. Outside the U.S., neighborhoods are left out, so a drop in Scarborough counts for Toronto.

Suburbs stay separate in the list. Cicero, Illinois, is its own place, and it's the map that shows it as part of Chicago until you zoom in.

**You can use it without the rest of Guestmap.** It's a small TypeScript program that reads four free downloads and writes the list to `out/places.json`, one entry per place:

```json
{ "id": 1005560500, "name": "Oshkosh", "region": "Wisconsin", "country": "US", "lat": 44.023168, "lon": -88.56226, "source": "census" }
```

IDs stay the same each time you rebuild the list, so it's safe to store them. To use higher cutoffs, change the numbers in [`src/rules.ts`](tools/gazetteer/src/rules.ts). Going below 5,000 outside the U.S. also takes a bigger GeoNames download. The [gazetteer README](tools/gazetteer/README.md) has the downloads and the steps, and [ADR-0004](docs/adr/adr-0004-place-list.md) has the reasoning.

## What's where

| Folder | What's in it |
| --- | --- |
| `src/` | Firmware for the chip: Wi-Fi, clock, web server, and flash storage |
| `lib/guestmap_core/` | The logic: places, counts, rate limits, and the API. It doesn't depend on the chip, so it's tested on a PC |
| `web/` | The page visitors see, with a mock API for working on it without a chip |
| `tools/gazetteer/` | Builds the place list from Census Bureau and GeoNames data |
| `tools/restore/` | Turns backups of the drops back into a file the chip can read |
| `test/` | Tests for the core logic |

## Try the page without a chip

You need [Node.js](https://nodejs.org) 22 or newer.

```
cd web
npm install
npm run dev
```

The mock API answers the way the chip would, with a few made up drops.

## Build it for a chip

You need [PlatformIO](https://platformio.org), Node.js, and an ESP32-S3 board with 16 MB of flash and 8 MB of PSRAM (sold as "N16R8").

1. **Add your Wi-Fi.** Copy `include/secrets.example.h` to `include/secrets.h` and fill it in. The chip only uses 2.4 GHz networks.
2. **Build the page:** in `web/`, run `npm install` and `npm run build`.
3. **Build the place list:** follow [`tools/gazetteer/README.md`](tools/gazetteer/README.md). It uses free downloads and a free Census API key.
4. **Upload** the `esp32s3` environment with PlatformIO, then open the serial monitor. It prints the address to open.

Your Wi-Fi password is compiled into the firmware, so don't share the built files.

Cloudflare is optional. Without it, everything works on your own network, except that the map can't guess where to start the pin.

## Tests

```
pio test -e native
```

This runs the core logic's tests on your PC and needs a C++ compiler such as GCC. `web/`, `tools/gazetteer/`, and `tools/restore/` each have their own tests, run with `npm test`.

## Credits and license

The code is under the [MIT license](LICENSE), so help yourself.

- Places outside the U.S. come from [GeoNames](https://www.geonames.org/) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). If you use a list built with this tool, please keep that credit.
- U.S. places come from the [Census Bureau](https://www.census.gov/) and are in the public domain.
- Map data is © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors, drawn with [Leaflet](https://leafletjs.com/).
- The page is set in Roboto, under the SIL Open Font License.

Made by Matt Mutz.
