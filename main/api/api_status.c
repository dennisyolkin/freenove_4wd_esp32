#include "api/api_status.h"

#include <stdio.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "hardware/battery_monitor.h"
#include "http/http_util.h"
#include "net/wifi.h"
#include "system/firmware_update.h"

/* Why the chip last (re)started — e.g. "panic" means a crash, "brownout" a voltage dip. */
static const char *reset_reason_str(esp_reset_reason_t reason)
{
    switch (reason) {
    case ESP_RST_POWERON:    return "power_on";
    case ESP_RST_EXT:        return "external_pin";
    case ESP_RST_SW:         return "software";
    case ESP_RST_PANIC:      return "panic";
    case ESP_RST_INT_WDT:    return "interrupt_watchdog";
    case ESP_RST_TASK_WDT:   return "task_watchdog";
    case ESP_RST_WDT:        return "other_watchdog";
    case ESP_RST_DEEPSLEEP:  return "deep_sleep";
    case ESP_RST_BROWNOUT:   return "brownout";
    case ESP_RST_SDIO:       return "sdio";
    case ESP_RST_USB:        return "usb";
    case ESP_RST_JTAG:       return "jtag";
    case ESP_RST_EFUSE:      return "efuse";
    case ESP_RST_PWR_GLITCH: return "power_glitch";
    case ESP_RST_CPU_LOCKUP: return "cpu_lockup";
    default:                 return "unknown";
    }
}

/* One kind of memory, or null if the board doesn't have it (total 0). */
static void add_heap_region(cJSON *heap, const char *name, uint32_t caps)
{
    size_t total = heap_caps_get_total_size(caps);
    if (total == 0) {
        cJSON_AddNullToObject(heap, name);
        return;
    }
    cJSON *region = cJSON_AddObjectToObject(heap, name);
    cJSON_AddNumberToObject(region, "total", total);
    cJSON_AddNumberToObject(region, "free", heap_caps_get_free_size(caps));
    /* Lowest free heap since boot ("low-water mark"); a steadily falling value hints at a leak. */
    cJSON_AddNumberToObject(region, "min_free", heap_caps_get_minimum_free_size(caps));
    /* Biggest single allocation possible now; far below `free` means the heap is fragmented. */
    cJSON_AddNumberToObject(region, "largest_block", heap_caps_get_largest_free_block(caps));
}

/*
 * Internal RAM and PSRAM are reported separately: Wi-Fi, DMA buffers and task stacks need the
 * small internal RAM, so a combined number (mostly PSRAM) would hide that it is running out.
 * MALLOC_CAP_8BIT leaves out leftover instruction RAM, which malloc() can't use for data.
 */
static void add_heap(cJSON *root)
{
    cJSON *heap = cJSON_AddObjectToObject(root, "heap");
    add_heap_region(heap, "internal", MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    add_heap_region(heap, "psram", MALLOC_CAP_SPIRAM);
}

static void add_wifi(cJSON *root)
{
    cJSON *wifi = cJSON_AddObjectToObject(root, "wifi");
    wifi_info_t info;
    if (wifi_get_info(&info) != ESP_OK || !info.connected) {
        cJSON_AddBoolToObject(wifi, "connected", false);
        return;
    }

    char ip[16]; /* "255.255.255.255" + NUL */
    snprintf(ip, sizeof(ip), IPSTR, IP2STR(&info.ip));

    cJSON_AddBoolToObject(wifi, "connected", true);
    cJSON_AddStringToObject(wifi, "ssid", info.ssid);
    cJSON_AddNumberToObject(wifi, "rssi", info.rssi);
    cJSON_AddStringToObject(wifi, "ip", ip);
}

static const char *battery_state_str(battery_state_t state)
{
    switch (state) {
    case BATTERY_LOW:   return "low";
    case BATTERY_EMPTY: return "empty";
    default:            return "ok";
    }
}

/* {"present": true, "voltage_mv": 7620, "percent": 54, "state": "ok"}, {"present": false}, or null
 * if unreadable. */
static void add_battery(cJSON *root)
{
    battery_status_t status;
    if (battery_monitor_get(&status) != ESP_OK) {
        cJSON_AddNullToObject(root, "battery");
        return;
    }
    cJSON *battery = cJSON_AddObjectToObject(root, "battery");
    cJSON_AddBoolToObject(battery, "present", status.present);
    if (status.present) {
        cJSON_AddNumberToObject(battery, "voltage_mv", status.voltage_mv);
        cJSON_AddNumberToObject(battery, "percent", status.percent);
        cJSON_AddStringToObject(battery, "state", battery_state_str(status.state));
    }
}

static void add_firmware(cJSON *root)
{
    /* Embedded at build time; `version` comes from `git describe` (e.g. "e4e1e12-dirty"). */
    const esp_app_desc_t *app = esp_app_get_description();
    const esp_partition_t *running = esp_ota_get_running_partition();

    cJSON *fw = cJSON_AddObjectToObject(root, "firmware");
    cJSON_AddStringToObject(fw, "version", app->version);
    cJSON_AddStringToObject(fw, "idf", app->idf_ver);
    cJSON_AddStringToObject(fw, "partition", running ? running->label : "unknown");
    cJSON_AddBoolToObject(fw, "confirmed", firmware_confirmed());
}

static esp_err_t handle_get_status(httpd_req_t *req)
{
    /*
     * cJSON builds an in-memory tree (heap-allocated). The cJSON_Add* functions return NULL
     * and do nothing if their parent is NULL, so a failed allocation can't crash us here;
     * we only need to check the root and the final serialization (done in http_send_json).
     */
    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }

    cJSON_AddNumberToObject(root, "uptime_s", (double)(esp_timer_get_time() / 1000000));
    add_heap(root);
    add_wifi(root);
    add_battery(root);
    add_firmware(root);
    cJSON_AddStringToObject(root, "reset_reason", reset_reason_str(esp_reset_reason()));

    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root); /* frees the whole tree */
    if (err == ESP_OK) {
        firmware_confirm(); /* someone reached the car, so the next update will work too */
    }
    return err;
}

esp_err_t api_status_register(httpd_handle_t server)
{
    return http_register_get(server, "/api/status", handle_get_status);
}
