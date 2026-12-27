#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * The last crash. When the firmware crashes, ESP-IDF saves the stacks and registers of all tasks to
 * the `coredump` flash partition (replacing the previous dump) and restarts.
 *
 * GET /api/crash — summary of the saved dump, or {"crash": null}:
 *   {"crash": {"reason": "assert failed: ...",   what went wrong
 *              "task": "httpd",                  the task that crashed
 *              "build_id": "1f2e3d4c",           the build that crashed, as in /api/system
 *              "backtrace": ["0x400d1234", ...], code addresses, innermost call first
 *              "backtrace_ok": true}}            false: damaged, so the last addresses may be wrong
 * POST /api/crash/clear — delete the dump; answers {"crash": null}.
 *
 * The full dump is only available over USB (`idf.py coredump-info`): the stacks can hold private
 * data such as the Wi-Fi password, and the API has no login.
 */
esp_err_t api_crash_register(httpd_handle_t server);
