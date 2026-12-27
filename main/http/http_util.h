#pragma once

#include <stdbool.h>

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

/**
 * Read the request body and parse it as a JSON object.
 * On success `*out` is a cJSON tree the caller must cJSON_Delete().
 * On failure an error response (400/413/500) has already been sent and ESP_FAIL is returned;
 * the handler should then just return ESP_OK.
 */
esp_err_t http_read_json(httpd_req_t *req, cJSON **out);

/** Convert a JSON value to an int: true if it is a whole number within [min, max]. */
bool http_json_to_int(const cJSON *item, int min, int max, int *value);

/**
 * Read an integer field from a JSON object.
 * Returns false (with `*value` untouched) if the field is missing; sets `*valid` to false if it is
 * present but not an integer within [min, max].
 */
bool http_json_int(const cJSON *obj, const char *name, int min, int max, int *value, bool *valid);

/**
 * True if the request comes from the car's own page, or from a program that isn't a browser.
 * Browsers name the website that made a request in the Origin header; ours matches Host.
 */
bool http_is_same_origin(httpd_req_t *req);

/**
 * True if the request is addressed to the car's own name or an IP address (Host header).
 *
 * http_is_same_origin() alone can be tricked by DNS rebinding: a website lets its own name point to
 * the car's address, so that the browser takes the car for a part of the website. Origin and Host
 * then match, but both hold the website's name.
 */
bool http_is_own_host(httpd_req_t *req);

/**
 * Register `handler` for GET requests to `uri`, which must not change anything: other websites can
 * cause them. Requests addressed to another name get a 403 (see http_is_own_host()).
 * The handler must not use `req->user_ctx`.
 */
esp_err_t http_register_get(httpd_handle_t server, const char *uri,
                            esp_err_t (*handler)(httpd_req_t *req));

/**
 * Register `handler` for POST requests to `uri`. Use this for everything that makes the car do
 * something: requests from other websites, or addressed to another name, get a 403 and never reach
 * the handler.
 * The handler must not use `req->user_ctx`.
 */
esp_err_t http_register_command(httpd_handle_t server, const char *uri,
                                esp_err_t (*handler)(httpd_req_t *req));
