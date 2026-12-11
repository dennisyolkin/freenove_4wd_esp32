#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * POST /api/buzzer       {"notes": [[freq_hz, duration_ms], ...]}  play in the background
 *                        freq_hz 0 = pause, else 50..10000; duration 10..5000 ms;
 *                        at most 32 notes and 10 s in total. Replaces what is playing.
 * POST /api/buzzer/stop  stop immediately.
 * Both answer {"playing": bool}.
 */
esp_err_t api_buzzer_register(httpd_handle_t server);
