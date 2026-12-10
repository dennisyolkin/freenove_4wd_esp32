#include "discovery.h"

#include "esp_check.h"
#include "esp_log.h"
#include "mdns.h"

static const char *TAG = "discovery";

esp_err_t discovery_start(const char *hostname)
{
    /*
     * The mDNS responder listens on the network interfaces and answers queries
     * for "<hostname>.local". It follows Wi-Fi connect/disconnect events by itself,
     * so it can be started before the connection is up.
     */
    ESP_RETURN_ON_ERROR(mdns_init(), TAG, "mdns_init");
    ESP_RETURN_ON_ERROR(mdns_hostname_set(hostname), TAG, "set mDNS hostname");
    ESP_RETURN_ON_ERROR(mdns_instance_name_set("Freenove 4WD minicar"), TAG, "set mDNS instance name");

    ESP_LOGI(TAG, "Announcing as %s.local", hostname);
    return ESP_OK;
}
