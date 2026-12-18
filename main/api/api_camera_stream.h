#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/camera/stream  live MJPEG (multipart/x-mixed-replace), plays in an <img> tag.
 *
 * Runs in its own task (async request), so the web server keeps answering other requests.
 * One stream at a time: a new viewer takes over and the previous stream ends.
 * Registered by api_camera_register().
 */
esp_err_t api_camera_stream_register(httpd_handle_t server);

/* True while a client is receiving the stream. */
bool api_camera_stream_active(void);
