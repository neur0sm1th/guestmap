// Typed client for the Guestmap API (docs/api/api-v1.md).

export type View = "all" | "recent";

export interface Coordinates {
  lat: number;
  lon: number;
}

export interface Place extends Coordinates {
  id: number;
  name: string;
  region: string;
  country: string;
  count: number;
}

export interface DroppedPlace extends Place {
  recentCount: number;
}

export interface PlacesResponse {
  view: View;
  windowDays: number;
  generatedAt: string;
  places: Place[];
}

export type ErrorCode =
  | "invalid_coordinates"
  | "body_too_large"
  | "no_place_nearby"
  | "rate_limited"
  | "unknown_view"
  | "unavailable";

export class ApiError extends Error {
  constructor(
    public readonly status: number,
    public readonly code: ErrorCode | "network",
    message: string,
    public readonly retryAfterSeconds?: number,
  ) {
    super(message);
  }
}

async function request<T>(path: string, init?: RequestInit): Promise<T> {
  let res: Response;
  try {
    res = await fetch(path, init);
  } catch {
    throw new ApiError(0, "network", "Couldn't reach the server.");
  }
  if (res.ok) return (await res.json()) as T;

  let code: ErrorCode = "unavailable";
  let message = `Request failed (${res.status}).`;
  try {
    const body = (await res.json()) as { error?: ErrorCode; message?: string };
    if (body.error) code = body.error;
    if (body.message) message = body.message;
  } catch {
    // Non-JSON error body; keep the defaults.
  }
  const retry = res.headers.get("Retry-After");
  throw new ApiError(res.status, code, message, retry ? Number(retry) : undefined);
}

export async function whereAmI(): Promise<Coordinates | null> {
  const body = await request<{ suggestion: Coordinates | null }>("/api/whereami");
  return body.suggestion;
}

export async function getPlaces(view: View): Promise<PlacesResponse> {
  return request<PlacesResponse>(`/api/places?view=${view}`);
}

export async function dropAt(point: Coordinates): Promise<DroppedPlace> {
  const body = await request<{ place: DroppedPlace }>("/api/drops", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ lat: point.lat, lon: point.lon }),
  });
  return body.place;
}
