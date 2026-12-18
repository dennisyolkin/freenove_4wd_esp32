#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET /api/camera         {"sensor": "OV2640", "running": false, "streaming": false, "width": 640,
 *                          "height": 480, "jpeg_quality": 12, "vflip": true, "hmirror": true}
 *                         running: the camera stops itself after 30 s without frames.
 * GET /api/camera.jpg     one fresh frame as image/jpeg; starts the camera if needed (~1.1 s)
 * GET /api/camera/stream  live MJPEG, one viewer at a time (see api/api_camera_stream.h)
 *
 * All answer 503 if the camera did not initialise.
 */
esp_err_t api_camera_register(httpd_handle_t server);
