#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/camera.jpg  one fresh frame as image/jpeg; starts the camera if needed (~1.1 s)
 *
 * Runs in its own task (async request), so the web server keeps answering other requests, the
 * emergency stop above all. Requests are served one after the other; 503 if too many are waiting.
 * Registered by api_camera_register().
 */
esp_err_t api_camera_snapshot_register(httpd_handle_t server);
