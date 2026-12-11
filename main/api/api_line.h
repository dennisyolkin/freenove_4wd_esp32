#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/line  {"left": bool, "middle": bool, "right": bool}
 *                true = the sensor sees a dark line (or no surface: car lifted).
 */
esp_err_t api_line_register(httpd_handle_t server);
