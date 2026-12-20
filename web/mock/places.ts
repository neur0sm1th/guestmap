// A tiny stand-in for the real place list, used when the generated list
// (tools/gazetteer/out/places.json) hasn't been built. IDs are mock values.
// Coordinates are approximate city centers.
export interface MockPlace {
  id: number;
  name: string;
  region: string;
  country: string;
  lat: number;
  lon: number;
}

export const MOCK_PLACES: MockPlace[] = [
  { id: 1, name: "Oshkosh", region: "Wisconsin", country: "US", lat: 44.0247, lon: -88.5426 },
  { id: 2, name: "Appleton", region: "Wisconsin", country: "US", lat: 44.2619, lon: -88.4154 },
  { id: 3, name: "Fond du Lac", region: "Wisconsin", country: "US", lat: 43.775, lon: -88.4388 },
  { id: 4, name: "Green Bay", region: "Wisconsin", country: "US", lat: 44.5192, lon: -88.0198 },
  { id: 5, name: "Milwaukee", region: "Wisconsin", country: "US", lat: 43.0389, lon: -87.9065 },
  { id: 6, name: "Madison", region: "Wisconsin", country: "US", lat: 43.0731, lon: -89.4012 },
  { id: 7, name: "Chicago", region: "Illinois", country: "US", lat: 41.8781, lon: -87.6298 },
  { id: 8, name: "Cicero", region: "Illinois", country: "US", lat: 41.8456, lon: -87.7539 },
  { id: 9, name: "Minneapolis", region: "Minnesota", country: "US", lat: 44.9778, lon: -93.265 },
  { id: 10, name: "New York", region: "New York", country: "US", lat: 40.7128, lon: -74.006 },
  { id: 11, name: "Los Angeles", region: "California", country: "US", lat: 34.0522, lon: -118.2437 },
  { id: 12, name: "Seattle", region: "Washington", country: "US", lat: 47.6062, lon: -122.3321 },
  { id: 13, name: "Austin", region: "Texas", country: "US", lat: 30.2672, lon: -97.7431 },
  { id: 14, name: "Toronto", region: "Ontario", country: "CA", lat: 43.6532, lon: -79.3832 },
  { id: 15, name: "Mexico City", region: "", country: "MX", lat: 19.4326, lon: -99.1332 },
  { id: 16, name: "London", region: "England", country: "GB", lat: 51.5074, lon: -0.1278 },
  { id: 17, name: "Berlin", region: "", country: "DE", lat: 52.52, lon: 13.405 },
  { id: 18, name: "Tokyo", region: "", country: "JP", lat: 35.6762, lon: 139.6503 },
  { id: 19, name: "Sydney", region: "New South Wales", country: "AU", lat: -33.8688, lon: 151.2093 },
  { id: 20, name: "São Paulo", region: "", country: "BR", lat: -23.5505, lon: -46.6333 },
];

// Starting counts so the map isn't empty. Places are named rather than given IDs,
// so the same seeds work with this sample list and with the generated place list.
// [name, country, region ("" matches any), all-time drops, drops in the recent window]
export const SEED_COUNTS: [string, string, string, number, number][] = [
  ["Oshkosh", "US", "Wisconsin", 14, 4],
  ["Appleton", "US", "Wisconsin", 5, 1],
  ["Green Bay", "US", "Wisconsin", 3, 0],
  ["Milwaukee", "US", "Wisconsin", 8, 2],
  ["Madison", "US", "Wisconsin", 6, 0],
  ["Chicago", "US", "Illinois", 21, 5],
  ["Cicero", "US", "Illinois", 2, 1],
  ["Minneapolis", "US", "Minnesota", 4, 0],
  ["New York", "US", "New York", 9, 2],
  ["London", "GB", "England", 3, 1],
  ["Tokyo", "JP", "", 1, 0],
];
