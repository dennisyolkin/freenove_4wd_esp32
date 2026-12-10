/*
 * Freenove 4WD Car (ESP32) firmware — entry point.
 *
 * main.c only initialises shared system services and wires modules together;
 * the actual functionality lives in its own modules (wifi.c, discovery.c, ...).
 */

#include <stdbool.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "discovery.h"
#include "http_server.h"
#include "wifi.h"

static const char *TAG = "main";

#define WIFI_CONNECT_TIMEOUT_MS 30000

/* NVS (non-volatile storage in flash) is used by the Wi-Fi driver to store calibration data. */
static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        /* Partition is full or was written by a newer format: wipe it and retry. */
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting %s", CONFIG_MINICAR_HOSTNAME);

    /* System-wide services shared by all networking modules. */
    init_nvs();
    ESP_ERROR_CHECK(esp_netif_init());                /* TCP/IP stack */
    ESP_ERROR_CHECK(esp_event_loop_create_default()); /* default event loop for system events */

    if (wifi_start() != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi could not be started, networking disabled");
        return;
    }

    bool mdns_ok = discovery_start(CONFIG_MINICAR_HOSTNAME) == ESP_OK;
    if (!mdns_ok) {
        ESP_LOGW(TAG, "mDNS unavailable, use the IP address instead");
    }

    /* The server listens on all interfaces, so it can start before Wi-Fi is connected
     * and keeps working across reconnects. */
    if (http_server_start() != ESP_OK) {
        ESP_LOGE(TAG, "HTTP server could not be started");
    } else if (mdns_ok) {
        discovery_advertise_http(HTTP_SERVER_PORT);
    }

    if (wifi_wait_connected(WIFI_CONNECT_TIMEOUT_MS) != ESP_OK) {
        ESP_LOGW(TAG, "Not connected after %d s, still trying in the background",
                 WIFI_CONNECT_TIMEOUT_MS / 1000);
    }
}
