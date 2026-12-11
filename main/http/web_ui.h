#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

/*
 * GET / — the web UI (web/ folder), built by Vite into a single gzipped
 * index.html and embedded into the firmware at build time.
 */
esp_err_t web_ui_register(httpd_handle_t server);
