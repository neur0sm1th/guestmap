# ADR-0001 Firmware platform

Dec 18, 2026 · @Matt Mutz

**Decision:** Guestmap’s ESP32-S3 firmware is written in C++ using the Arduino framework, built with PlatformIO in VS Code. Accepted.

## Context

Guestmap (PRD-0001) runs a small public web server on an ESP32-S3 DevKitC-1 N16R8 board. The firmware serves one page and a few JSON endpoints, stores per-place counts in flash, and sits behind a Cloudflare Tunnel.

- Development, testing, and most debugging should happen on the PC, with the chip as a thin final layer.
- The editor is VS Code; Visual Studio isn’t part of the workflow.
- The project should ship, not become a language study. TypeScript on the front end is already the main learning goal.

## Options considered

| Option | For | Against |
| --- | --- | --- |
| **C++, Arduino, PlatformIO** (chosen) | Largest ESP32 ecosystem and most examples; first-class VS Code workflow; `native` test environment runs unit tests on the PC; prior C++ experience | Manual memory safety for a public-facing parser |
| C# on .NET nanoFramework | Familiar language | Best debugging is in Visual Studio; support for this board variant unverified; smaller community |
| Rust (esp-rs) | Memory safety suits an internet-facing HTTP parser | Learning Rust, embedded, and TypeScript at once; fewer examples; separate toolchain from PlatformIO |

## Consequences

- The repo lives on Windows (`C:\code\guestmap`) so USB flashing works without WSL passthrough.
- `platformio.ini` has two environments: `esp32s3` for the board, with 16 MB flash and octal PSRAM enabled, and `native` for PC unit tests.
- Core logic (place snapping, counts, rolling window) stays free of hardware calls so both environments can build it. A GCC install on Windows (for example, MSYS2) is needed for `native`.
- Because C++ doesn’t guard memory, the HTTP layer gets strict limits: capped request size, timeouts, and fuzz-style tests on the PC.
- Rust remains an option for a later rewrite if the HTTP layer proves fragile.
