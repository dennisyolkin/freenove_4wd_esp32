#include "net/discovery.h"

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

esp_err_t discovery_advertise_http(uint16_t port)
{
    /* DNS-SD service record: "<instance name>._http._tcp.local" pointing at <hostname>.local:<port>. */
    ESP_RETURN_ON_ERROR(mdns_service_add(NULL, "_http", "_tcp", port, NULL, 0), TAG, "add _http service");
    ESP_LOGI(TAG, "Advertising HTTP service on port %u", port);
    return ESP_OK;
}
