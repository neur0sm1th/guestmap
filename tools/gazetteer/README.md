# Gazetteer generator

Builds Guestmap's place list from public data, following ADR-0004:

- **US (50 states and DC):** every incorporated place, plus census-designated places (CDPs) of 1,000 people or more. Source: U.S. Census Bureau.
- **Everywhere else, including Puerto Rico:** places of 5,000 people or more, leaving out neighborhoods and historical places. Source: GeoNames (CC BY 4.0).

The rules live in `src/rules.ts`.

## Inputs

Put these four files in `data/` (ignored by Git, so record the download date somewhere if it matters):

| File | Where it comes from |
| --- | --- |
| `cities5000.txt` | `cities5000.zip` from https://download.geonames.org/export/dump/ (unzip it) |
| `admin1CodesASCII.txt` | Same GeoNames folder (state and province names) |
| `*Gaz_place_national.txt` | Census Gazetteer files, "Places" national file: https://www.census.gov/geographies/reference-files/time-series/geo/gazetteer-files.html (unzip it) |
| `census-pop-2020.json` | 2020 Census population for every place, from the Census API (below) |

In PowerShell, from this folder:

```powershell
mkdir data
cd data
Invoke-WebRequest https://download.geonames.org/export/dump/cities5000.zip -OutFile cities5000.zip
Expand-Archive cities5000.zip .
Invoke-WebRequest https://download.geonames.org/export/dump/admin1CodesASCII.txt -OutFile admin1CodesASCII.txt
$key = "YOUR_CENSUS_API_KEY"   # free; see "Census API key" below
Invoke-WebRequest "https://api.census.gov/data/2020/dec/pl?get=P1_001N&for=place:*&in=state:*&key=$key" -OutFile census-pop-2020.json
# Then download and unzip the Census "Places" national Gazetteer file into this folder by hand.
cd ..
```

### Census API key

The Census API requires a key for every request; without one it answers with a "Missing Key" web page instead of data. Keys are free: request one at https://api.census.gov/data/key_signup.html and it arrives by email. Keep it out of the repo (it's only used for this download, and `data/` is ignored by Git).

## Run

```powershell
npm install
npm test        # rules, checked against small samples in test/fixtures
npm run build   # reads data/, writes out/places.json, prints a summary, and embeds the list in the firmware
npm run embed   # only the last step: turns the existing out/places.json into firmware source
```

The summary shows counts per source, an estimate of the list's size on the chip, and spot checks for a few known places (Oshkosh, Omro, Cicero, Chicago, Toronto).

`out/places.json` records the source file names, the rules, and the counts alongside the places, so any list can be traced back to how it was made.

`npm run embed` writes the list to `src/generated/places.inc`, sorted by latitude so the chip can search it quickly (ADR-0005). That file isn't committed, so a fresh clone needs this step, and the one in `web/README.md`, before the firmware will build.
