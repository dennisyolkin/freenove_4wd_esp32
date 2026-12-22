#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/system — facts that stay the same until the next restart or update:
 * chip, flash and PSRAM size, firmware build, contents of the two app slots.
 * Values that change while running are in /api/status, which the web UI polls.
 *
 * {"chip": {"model": "esp32", "revision": "v3.1", "cores": 2, "cpu_mhz": 160, "mac": "aa:bb:..."},
 *  "flash_bytes": 4194304, "psram_bytes": 8388608,   (chip sizes; only 4 MB of PSRAM can be mapped)
 *  "firmware": {"version": "3b721ed", "build_id": "1f2e3d4c", "built": "Dec 22 2026 20:15:00", "idf": "v6.1"},
 *  "slots": [{"label": "ota_0", "size_bytes": 1966080, "running": true,
 *             "image": {"version": "3b721ed", "size_bytes": 1137680}},
 *            {"label": "ota_1", "size_bytes": 1966080, "running": false, "image": null}]}
 */
esp_err_t api_system_register(httpd_handle_t server);
