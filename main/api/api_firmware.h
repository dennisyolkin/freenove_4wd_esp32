#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * POST /api/firmware  install a new version. The body is the .bin file itself.
 *
 * Answers {"version": "<new version>"}, then restarts into it. The wheels and buzzer stop first, and
 * the car answers nothing else meanwhile. On an error the current version stays:
 *   400  not firmware for this car, damaged, or not signed with our key
 *   409  the running version is new itself and not confirmed yet (see firmware_update.h)
 *   413  too big
 */
esp_err_t api_firmware_register(httpd_handle_t server);
