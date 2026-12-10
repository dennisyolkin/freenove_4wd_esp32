#pragma once

#include <stdint.h>
#include "esp_err.h"

/*
 * Wi-Fi station (client) mode: connects the car to the network configured
 * in menuconfig (Minicar configuration -> Wi-Fi) and reconnects automatically
 * whenever the connection is lost.
 *
 * Requires esp_netif_init() and esp_event_loop_create_default() to be called first.
 */

/** Start Wi-Fi and begin connecting. Returns immediately (non-blocking). */
esp_err_t wifi_start(void);

/**
 * Block until the car has an IP address or the timeout expires.
 * Returns ESP_OK when connected, ESP_ERR_TIMEOUT otherwise
 * (connection attempts continue in the background either way).
 */
esp_err_t wifi_wait_connected(uint32_t timeout_ms);
