#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/distance  {"distance_mm": 532}, or {"distance_mm": null} when nothing is in range.
 *                    Latest reading of the background measurement (hardware/distance_monitor.h).
 */
esp_err_t api_distance_register(httpd_handle_t server);
