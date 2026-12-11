#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET  /api/matrix  {"rows": ["................", ... 8 rows], "brightness": 0..15}
 * POST /api/matrix  same format; both fields optional, at least one required.
 *                   Each row is 16 characters, '.' = off, '#' = on, row 0 = top,
 *                   as seen from in front of the car. Answers like GET.
 */
esp_err_t api_matrix_register(httpd_handle_t server);
