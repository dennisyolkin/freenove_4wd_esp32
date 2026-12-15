#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET  /api/leds      {"brightness": 32, "leds": [[255, 0, 0], ... 12 entries]}
 * POST /api/leds      {"color": [r, g, b]}            all LEDs the same colour
 *                     {"leds": [[r, g, b], ... 12]}   each LED separately
 *                     {"brightness": 0..128}          alone or with one of the above
 *                     Colours are 0..255 per channel, scaled by the brightness when sent.
 * POST /api/leds/off  all LEDs off (brightness unchanged)
 * All answer with the GET state.
 */
esp_err_t api_leds_register(httpd_handle_t server);
