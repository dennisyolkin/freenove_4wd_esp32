#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/ir  {"last": {"address": 0, "command": 64, "key": "plus", "repeats": 2, "age_ms": 830},
 *               "presses": 12}
 *              "last" is the last key press, null until one was received; "key" is null for unknown
 *              codes. "repeats" counts repeat codes since that press (~one per 108 ms held);
 *              "age_ms" is the time since the last signal, so a small value means "still held".
 */
esp_err_t api_ir_register(httpd_handle_t server);
