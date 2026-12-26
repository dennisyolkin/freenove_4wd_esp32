#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * WebSocket /api/drive: live driving over one connection that stays open.
 *
 * The page sends small JSON messages, and the car answers each one, in order:
 *   {"left": -100..100, "right": -100..100}   drive; expires after 500 ms unless repeated
 *   {}                                        no command, just checks the connection
 * Answers: {"left": 40, "right": 40}, or {"error": "<message>"}.
 *
 * One driver at a time: a new connection takes over. The old one gets {"taken_over": true}, should
 * close, and its messages are ignored from then on.
 * The car stops at a takeover and when the driver's connection closes.
 */
esp_err_t api_drive_register(httpd_handle_t server);
