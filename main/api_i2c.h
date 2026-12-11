#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/i2c — live scan of the I2C bus: each known chip with found/missing,
 * plus any unexpected addresses that answered.
 */
esp_err_t api_i2c_register(httpd_handle_t server);
