#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET  /api/servos  {"servos": [{"name": "pan", "angle": 90, "min": 0, "max": 180}, ...]}
 * POST /api/servos  {"servo": "pan" | "tilt", "angle": <deg within min..max>}
 *                   answers like GET.
 */
esp_err_t api_servos_register(httpd_handle_t server);
