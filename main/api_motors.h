#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * POST /api/motors       drive for a limited time, then stop automatically:
 *                          {"left": -100..100, "right": -100..100, "duration_ms": 1..5000}
 *                          {"wheel": "m1".."m4", "speed": -100..100, "duration_ms": 1..5000}
 *                        duration_ms is optional (default 1000). Answers {"wheels": [m1, m2, m3, m4]}.
 * POST /api/motors/stop  stop immediately.
 */
esp_err_t api_motors_register(httpd_handle_t server);
