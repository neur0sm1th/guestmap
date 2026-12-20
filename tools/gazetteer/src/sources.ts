// Parsers for the downloaded source files. Each takes file text, so tests can pass small samples.

export interface GeoNamesCity {
  geonameId: number;
  name: string;
  lat: number;
  lon: number;
  featureCode: string;
  country: string;
  admin1: string;
  population: number;
}

// GeoNames cities file (cities5000.txt): tab-separated, no header, 19 columns.
export function parseGeoNamesCities(text: string): GeoNamesCity[] {
  const rows: GeoNamesCity[] = [];
  for (const line of lines(text)) {
    const f = line.split("\t");
    if (f.length < 15) continue;
    rows.push({
      geonameId: Number(f[0]),
      name: f[1],
      lat: Number(f[4]),
      lon: Number(f[5]),
      featureCode: f[7],
      country: f[8],
      admin1: f[10],
      population: Number(f[14]) || 0,
    });
  }
  return rows;
}

// GeoNames admin1CodesASCII.txt: "US.WI<tab>Wisconsin<tab>Wisconsin<tab>5279468".
// Returns a map from "US.WI" to "Wisconsin".
export function parseAdmin1(text: string): Map<string, string> {
  const map = new Map<string, string>();
  for (const line of lines(text)) {
    const [code, name] = line.split("\t");
    if (code && name) map.set(code, name);
  }
  return map;
}

export interface CensusPlace {
  usps: string; // state postal code
  geoid: string; // 7 digits: state FIPS + place FIPS
  name: string; // with the legal descriptor removed ("Oshkosh", not "Oshkosh city")
  funcstat: string;
  lat: number;
  lon: number;
}

// Census Gazetteer places file. Recent years are pipe-delimited, older ones tab-delimited;
// both have a header row, so columns are found by name.
export function parseCensusGazetteer(text: string): CensusPlace[] {
  const all = lines(text);
  if (all.length === 0) return [];
  const delimiter = all[0].includes("|") ? "|" : "\t";
  const header = all[0].split(delimiter).map((h) => h.trim());
  const col = (name: string): number => {
    const i = header.indexOf(name);
    if (i < 0) throw new Error(`Census Gazetteer file has no ${name} column`);
    return i;
  };
  const [usps, geoid, name, funcstat, lat, lon] = [
    col("USPS"), col("GEOID"), col("NAME"), col("FUNCSTAT"), col("INTPTLAT"), col("INTPTLONG"),
  ];
  return all.slice(1).map((line) => {
    const f = line.split(delimiter).map((v) => v.trim());
    return {
      usps: f[usps],
      geoid: f[geoid],
      name: stripLegalDescriptor(f[name]),
      funcstat: f[funcstat],
      lat: Number(f[lat]),
      lon: Number(f[lon]),
    };
  });
}

// Census API response for 2020 population by place:
// [["P1_001N","state","place"],["2464","01","00100"], ...]
// Returns a map from GEOID ("0100100") to population.
export function parseCensusPopulation(json: string): Map<string, number> {
  if (json.trimStart().startsWith("<")) {
    throw new Error(
      "census-pop-2020.json is a web page, not data. The Census API now needs a key; see README.md.",
    );
  }
  const rows = JSON.parse(json) as string[][];
  const header = rows[0];
  const [pop, state, place] = ["P1_001N", "state", "place"].map((h) => header.indexOf(h));
  if (pop < 0 || state < 0 || place < 0) {
    throw new Error("Census population file needs P1_001N, state, and place columns");
  }
  const map = new Map<string, number>();
  for (const r of rows.slice(1)) map.set(r[state] + r[place], Number(r[pop]));
  return map;
}

// Longest first, so "city and borough" wins over "borough".
const DESCRIPTORS = [
  "consolidated government", "metropolitan government", "metro government",
  "unified government", "city and borough", "urban county", "municipality",
  "corporation", "zona urbana", "comunidad", "township", "borough", "village",
  "city", "town", "CDP",
];

// "Oshkosh city" -> "Oshkosh"; "Indianapolis city (balance)" -> "Indianapolis".
export function stripLegalDescriptor(name: string): string {
  let n = name.replace(/\s*\(balance\)$/, "");
  for (const d of DESCRIPTORS) {
    if (n.endsWith(" " + d)) return n.slice(0, -(d.length + 1));
  }
  return n;
}

function lines(text: string): string[] {
  return text.split(/\r?\n/).filter((l) => l.trim() !== "" && !l.startsWith("#"));
}
