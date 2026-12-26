#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "esp_netif_ip_addr.h"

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

/** Snapshot of the current connection, for diagnostics. */
typedef struct {
    bool connected;      /* true when associated and an IP address is assigned */
    char ssid[33];       /* network name (max 32 chars + NUL) */
    int8_t rssi;         /* signal strength in dBm: -50 is excellent, -80 is poor */
    esp_ip4_addr_t ip;   /* use IP2STR/IPSTR to print */
} wifi_info_t;

/** Fill `info` with the current connection state. Fields other than `connected` are only valid when connected. */
esp_err_t wifi_get_info(wifi_info_t *info);

/**
 * Answer quickly (true) or save power (false, the default).
 *
 * In power save the radio sleeps between the router's beacons whenever there is little traffic, so
 * a message to the car may wait several hundred ms. Without it the radio always listens.
 */
esp_err_t wifi_set_low_latency(bool enabled);
