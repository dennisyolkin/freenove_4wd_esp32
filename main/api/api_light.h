#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/light  {"voltage_mv": 1580, "balance": -4}
 *                 balance -100..100: 0 = both photoresistors equally lit, negative = brighter on
 *                 the left, positive = brighter on the right.
 */
esp_err_t api_light_register(httpd_handle_t server);
