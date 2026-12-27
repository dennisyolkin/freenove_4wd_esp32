#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * WebSocket /api/drive: live driving and head movement over one connection that stays open.
 *
 * The page sends small JSON messages, and the car answers each one, in order:
 *   {"left": -100..100, "right": -100..100}   drive; expires after 500 ms unless repeated
 *   {"pan": 0..180, "tilt": 80..180}          turn the head (either one or both); doesn't expire
 *   {"horn": true}                            sound the horn; expires like driving. false ends it
 *   {}                                        no command, just checks the connection
 * One message can carry several commands.
 * Answers: {"left": 40, "right": 40, "pan": 90, "tilt": 90}, or {"error": "<message>"}.
 *
 * One driver at a time: a new connection takes over. The old one gets {"taken_over": true}, should
 * close, and its messages are ignored from then on.
 * The car stops at a takeover and when the driver's connection closes.
 */
esp_err_t api_drive_register(httpd_handle_t server);
