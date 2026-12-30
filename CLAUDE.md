# CLAUDE.md

Guidance for Claude Code when working in this repository.

## Project

Firmware for the Freenove 4WD Car Kit for ESP32 (ESP32-WROVER), written in C with ESP-IDF v6.1.
See `README.md` for the hardware list and roadmap.

## Working rules — this is an educational project

- **Never build the whole application in one go.** Work only on the step the user explicitly names.
- **Plan before code.** For every new step, first present the plan and the implementation options
  (with trade-offs and a recommendation), then wait for the user's agreement before writing code.
- **Small increments.** Each step should leave the project building and runnable on the car.
- **Explain as you go.** Briefly explain the ESP-IDF / FreeRTOS / hardware concepts behind non-obvious code.
- Do not add features, components or dependencies that the current step does not need.
- Keep `README.md` (roadmap checkboxes, structure, pinout) up to date when a step is completed.

## Code conventions

- C (ESP-IDF style): `snake_case`, 4-space indent, braces on their own line for functions.
- One module per hardware feature / subsystem; keep `main.c` thin (init + wiring).
- `main/` is grouped by layer: `net/` (connectivity), `http/` (server plumbing), `hardware/`
  (this car's devices), `control/` (decides what the car does), `system/` (the firmware itself), `api/` (one `api_<resource>.c` per REST resource). Includes are written
  from `main/`, e.g. `#include "hardware/motors.h"`; new source files are listed in `main/CMakeLists.txt`.
- Reusable drivers go into `components/<name>/` with a public header in `include/`.
- Log with `ESP_LOGx` and a per-file `TAG`; check errors with `ESP_ERROR_CHECK` or return `esp_err_t`.
- No magic numbers: pins, I²C addresses and channels are named constants (or Kconfig options) in one place.
- Secrets (Wi-Fi credentials, signing key) never go into committed files.
- Web UI (once chosen): well-structured, readable source — not a single inline HTML file.

## Agreed decisions

- **Networking:** Wi-Fi station mode only (joins the home network); no AP mode for now.
  Credentials and hostname come from Kconfig (`main/Kconfig.projbuild`, `CONFIG_MINICAR_*`).
- **Discovery:** mDNS hostname `minicar` → `http://minicar.local`.
- **IPv6:** link-local only (needed so mDNS answers AAAA queries quickly); SLAAC is disabled in
  `main/net/wifi.c`, because lwIP enables it per interface regardless of `CONFIG_LWIP_IPV6_AUTOCONFIG`.
  The API has no authentication, so the car must not get a globally routable address.
- **Web UI:** Vite + Preact + `@preact/signals` + TypeScript + plain CSS, in `web/`.
  Built into a few gzipped files and embedded into the firmware (`EMBED_FILES`);
  the web build is triggered from CMake, so `idf.py build` needs Node.js.
- **Flash layout:** custom `partitions.csv` — two 1920 KB OTA slots (no factory app) + 64 KB coredump;
  bootloader app rollback is enabled.
- **OTA:** the `.bin` is uploaded straight to the car (`POST /api/firmware`, `tools/ota.sh`), no update
  server. Images are signed with `ota_signing_key.pem` (git-ignored, never commit or print it). A new
  version is kept once `/api/status` has been read, else rolled back after 5 minutes
  (`main/system/firmware_update.c`). Over USB use `idf.py flash`, not `app-flash`.
- **Firmware version:** build time as `yyyyMMdd-hhmm`, set in the top-level `CMakeLists.txt`, not a git hash.
- **Flash writes:** pause the camera around anything that erases flash (`camera_pause()`).
- **Car API:** REST (`/api/...`) for one-off actions, WebSocket for live control and telemetry.
  Live control goes through `/api/drive` (`main/api/api_drive.c`, `web/src/state/drive.ts`): one driver at a
  time, commands expire after 500 ms, and connections from other websites are refused.

## Build

```bash
source ~/.espressif/tools/activate_idf_v6.1.sh
idf.py build
idf.py -p <PORT> flash monitor
```

- `sdkconfig` is generated and git-ignored; persistent settings go into `sdkconfig.defaults`.
- Verify that `idf.py build` succeeds after every change.
- Web UI: `cd web && npm run build` (type-check + bundle), `npm run format` (Prettier).
  Keep `web/src/api/types.ts` in sync with the JSON produced by `main/api/api_*.c`.

## Hardware reference

The vendor tutorial (Arduino sketches, schematic, datasheets) is in `../tutorial/`.
Use it to look up pins and I²C addresses; verify against the schematic, since sketches differ between kit revisions.
