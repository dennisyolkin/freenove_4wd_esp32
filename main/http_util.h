#pragma once

#include "cJSON.h"
#include "esp_err.h"
#include "esp_http_server.h"

/*
 * Helpers shared by all API handlers, so every endpoint answers in the same format.
 */

/** Serialize `json` and send it as a 200 response with JSON + no-cache headers. Does not free `json`. */
esp_err_t http_send_json(httpd_req_t *req, const cJSON *json);

/**
 * Send an error response with body {"error": "<message>"}.
 * `status` is a full status line such as HTTPD_400 or HTTPD_500 (from esp_http_server.h).
 */
esp_err_t http_send_error(httpd_req_t *req, const char *status, const char *message);
