#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/status — system health snapshot as JSON:
 * uptime, heap, Wi-Fi connection, firmware version/partition, last reset reason.
 */
esp_err_t api_status_register(httpd_handle_t server);
