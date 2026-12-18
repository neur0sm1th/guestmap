# ADR-0002 HTTP server

Dec 18, 2026 · @Matt Mutz

**Decision:** Guestmap serves HTTP with Espressif's `esp_http_server` component (part of ESP-IDF, available under the Arduino framework). Endpoint logic is written as plain functions in `guestmap_core`, and the server is a thin adapter around them. Accepted.

## Context

The firmware serves one page, its static files, and three JSON endpoints (`docs/api/api-v1.md`). Requests reach the chip only from `cloudflared` on the Pi, over the LAN, so traffic is well formed and comes from one client.

- The original idea echoed a Netduino web server built from raw TCP sockets, but writing an HTTP parser isn't a goal in itself.
- ADR-0001 asked the HTTP layer for strict limits (request size, timeouts) and PC-side tests.

## Options considered

| Option | For | Against |
| --- | --- | --- |
| **`esp_http_server`** (chosen) | Maintained by Espressif; parsing, multiple connections, and size limits built in; ships with the platform, no extra dependency | ESP-IDF C API, a little more ceremony than Arduino's wrappers |
| Arduino `WebServer` | Simplest; ships with the framework | One request at a time; fewer limit settings |
| ESPAsyncWebServer | Popular, fast | Third-party, with a history of maintainer handoffs and forks |
| Hand-written parser on TCP sockets | Echoes the Netduino project | Reinvents solved, security-sensitive code |

## Consequences

- Endpoint handlers live in `guestmap_core` as plain functions: a parsed request in, a response (status, headers, JSON body) out. They're unit-tested on the PC with the `native` environment.
- The `esp_http_server` adapter lives in `src/` and only converts between the server's request and response types and the core library's. It's tested on the device.
- Request limits come from `config.h` (`kMaxRequestBodyBytes`) and `esp_http_server`'s own settings (timeouts, header size, open sockets).
- Because handlers don't depend on the server, swapping servers later touches only the adapter.
