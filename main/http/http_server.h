#pragma once

#include "esp_err.h"

#define HTTP_SERVER_PORT 80

/*
 * HTTP server: owns the esp_http_server instance and the route table.
 * Each API area lives in its own api_<name>.c file and is registered here.
 */

/** Start the server on HTTP_SERVER_PORT and register all routes. */
esp_err_t http_server_start(void);
