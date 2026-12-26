#include "net/wifi.h"

#include <string.h>

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_net_stack.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "lwip/netif.h"
#include "sdkconfig.h"

#include "board.h"

static const char *TAG = "wifi";

/*
 * An event group is a set of flag bits that FreeRTOS tasks can wait on.
 * The event handlers below set/clear CONNECTED_BIT; wifi_wait_connected() waits for it.
 */
#define CONNECTED_BIT BIT0
static EventGroupHandle_t s_wifi_events;
static esp_netif_t *s_netif;

/*
 * Runs inside the lwIP TCP/IP task (via esp_netif_tcpip_exec): lwIP's internals are not
 * thread-safe, so its data structures may only be touched from that task.
 */
static esp_err_t disable_ipv6_slaac(void *ctx)
{
    struct netif *lwip_netif = esp_netif_get_netif_impl((esp_netif_t *)ctx);
    if (!lwip_netif) {
        return ESP_ERR_INVALID_STATE;
    }
    netif_set_ip6_autoconfig_enabled(lwip_netif, 0);
    return ESP_OK;
}

/*
 * IPv6 setup: link-local address only.
 *
 * Without any IPv6 address, mDNS can't answer AAAA (IPv6) queries for <hostname>.local,
 * and macOS then waits 5 s before falling back to IPv4. A link-local address (fe80::…,
 * derived from the MAC) fixes that and is never routable beyond the local network.
 *
 * lwIP enables SLAAC (taking a public address from router advertisements) on every
 * interface by default, regardless of CONFIG_LWIP_IPV6_AUTOCONFIG. We turn it off so the
 * car's unauthenticated API is not exposed on a globally routable address.
 */
static void setup_ipv6(void)
{
    if (esp_netif_tcpip_exec(disable_ipv6_slaac, s_netif) != ESP_OK) {
        ESP_LOGW(TAG, "Failed to disable IPv6 SLAAC");
    }
    if (esp_netif_create_ip6_linklocal(s_netif) != ESP_OK) {
        ESP_LOGW(TAG, "Failed to create IPv6 link-local address");
    }
}

/*
 * The Wi-Fi driver runs in its own task and reports what happens through the
 * default event loop. These handlers run in the event-loop task, so they must
 * return quickly and never block.
 */
static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    switch (id) {
    case WIFI_EVENT_STA_START:
        ESP_LOGI(TAG, "Connecting to \"%s\"...", CONFIG_MINICAR_WIFI_SSID);
        esp_wifi_connect();
        break;

    case WIFI_EVENT_STA_CONNECTED:
        /* Associated with the access point, no IP yet. The lwIP interface exists by now
         * (it is added on STA_START), so its IPv6 settings can be adjusted. */
        setup_ipv6();
        break;

    case WIFI_EVENT_STA_DISCONNECTED: {
        const wifi_event_sta_disconnected_t *event = data;
        xEventGroupClearBits(s_wifi_events, CONNECTED_BIT);
        ESP_LOGW(TAG, "Disconnected (reason %d), reconnecting...", event->reason);
        esp_wifi_connect();
        break;
    }

    default:
        break;
    }
}

static void on_ip_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    switch (id) {
    case IP_EVENT_STA_GOT_IP: {
        const ip_event_got_ip_t *event = data;
        ESP_LOGI(TAG, "Connected, IP address: " IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupSetBits(s_wifi_events, CONNECTED_BIT);
        break;
    }

    case IP_EVENT_GOT_IP6: {
        /* Fired once the link-local address passed duplicate-address detection.
         * The mDNS component listens for this event too and starts answering AAAA queries. */
        const ip_event_got_ip6_t *event = data;
        ESP_LOGI(TAG, "IPv6 address: " IPV6STR, IPV62STR(event->ip6_info.ip));
        break;
    }

    default:
        break;
    }
}

esp_err_t wifi_start(void)
{
    const char *ssid = CONFIG_MINICAR_WIFI_SSID;
    const char *password = CONFIG_MINICAR_WIFI_PASSWORD;

    if (strlen(ssid) == 0) {
        ESP_LOGE(TAG, "Wi-Fi SSID is not set: run `idf.py menuconfig` -> Minicar configuration -> Wi-Fi");
        return ESP_ERR_INVALID_STATE;
    }

    s_wifi_events = xEventGroupCreate();
    ESP_RETURN_ON_FALSE(s_wifi_events, ESP_ERR_NO_MEM, TAG, "failed to create event group");

    /* Network interface (lwIP TCP/IP stack + DHCP client) bound to the Wi-Fi station. */
    s_netif = esp_netif_create_default_wifi_sta();
    ESP_RETURN_ON_FALSE(s_netif, ESP_FAIL, TAG, "failed to create Wi-Fi netif");

    /* Hostname sent to the router via DHCP; must be set before the interface comes up. */
    ESP_RETURN_ON_ERROR(esp_netif_set_hostname(s_netif, CONFIG_MINICAR_HOSTNAME), TAG, "set hostname");

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init_config), TAG, "esp_wifi_init");

    ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                            on_wifi_event, NULL, NULL),
                        TAG, "register Wi-Fi event handler");
    ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                            on_ip_event, NULL, NULL),
                        TAG, "register IPv4 event handler");
    ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_GOT_IP6,
                                                            on_ip_event, NULL, NULL),
                        TAG, "register IPv6 event handler");

    wifi_config_t wifi_config = { 0 };
    strlcpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
    strlcpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password));
    /* Weakest security we accept; WPA2/WPA3 networks both satisfy WPA2_PSK. */
    wifi_config.sta.threshold.authmode = strlen(password) > 0 ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;

    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "set mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &wifi_config), TAG, "set config");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "esp_wifi_start"); /* triggers WIFI_EVENT_STA_START */
    /* Must follow esp_wifi_start(). The API counts in 0.25 dBm steps. See BOARD_WIFI_MAX_TX_POWER_DBM. */
    ESP_RETURN_ON_ERROR(esp_wifi_set_max_tx_power(BOARD_WIFI_MAX_TX_POWER_DBM * 4), TAG, "set tx power");

    return ESP_OK;
}

esp_err_t wifi_wait_connected(uint32_t timeout_ms)
{
    ESP_RETURN_ON_FALSE(s_wifi_events, ESP_ERR_INVALID_STATE, TAG, "wifi_start() not called");

    EventBits_t bits = xEventGroupWaitBits(s_wifi_events, CONNECTED_BIT,
                                           pdFALSE /* don't clear on exit */,
                                           pdTRUE /* wait for all bits */,
                                           pdMS_TO_TICKS(timeout_ms));
    return (bits & CONNECTED_BIT) ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t wifi_get_info(wifi_info_t *info)
{
    ESP_RETURN_ON_FALSE(info, ESP_ERR_INVALID_ARG, TAG, "info is NULL");
    *info = (wifi_info_t){ 0 };

    if (!s_wifi_events || !(xEventGroupGetBits(s_wifi_events) & CONNECTED_BIT)) {
        return ESP_OK; /* not connected: only `connected = false` is meaningful */
    }

    /* Details of the access point we're associated with, including live signal strength. */
    wifi_ap_record_t ap;
    ESP_RETURN_ON_ERROR(esp_wifi_sta_get_ap_info(&ap), TAG, "get AP info");

    esp_netif_ip_info_t ip_info;
    ESP_RETURN_ON_ERROR(esp_netif_get_ip_info(s_netif, &ip_info), TAG, "get IP info");

    info->connected = true;
    strlcpy(info->ssid, (const char *)ap.ssid, sizeof(info->ssid));
    info->rssi = ap.rssi;
    info->ip = ip_info.ip;
    return ESP_OK;
}

esp_err_t wifi_set_low_latency(bool enabled)
{
    return esp_wifi_set_ps(enabled ? WIFI_PS_NONE : WIFI_PS_MIN_MODEM);
}
