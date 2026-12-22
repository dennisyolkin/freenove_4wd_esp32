#include "api/api_i2c.h"

#include "cJSON.h"
#include "esp_log.h"

#include "http/http_util.h"
#include "hardware/i2c_bus.h"

static const char *TAG = "api_i2c";

static void add_known_devices(cJSON *root, const i2c_bus_scan_result_t *scan)
{
    const i2c_bus_known_device_t *known;
    size_t count = i2c_bus_known_devices(&known);

    cJSON *devices = cJSON_AddArrayToObject(root, "devices");
    for (size_t i = 0; i < count; i++) {
        cJSON *dev = cJSON_CreateObject();
        cJSON_AddNumberToObject(dev, "address", known[i].address);
        cJSON_AddStringToObject(dev, "chip", known[i].chip);
        cJSON_AddStringToObject(dev, "role", known[i].role);
        cJSON_AddBoolToObject(dev, "optional", known[i].optional);
        cJSON_AddBoolToObject(dev, "found", i2c_bus_scan_contains(scan, known[i].address));
        cJSON_AddItemToArray(devices, dev); /* the array takes ownership of `dev` */
    }
}

static void add_unexpected(cJSON *root, const i2c_bus_scan_result_t *scan)
{
    const i2c_bus_known_device_t *known;
    size_t known_count = i2c_bus_known_devices(&known);

    cJSON *unexpected = cJSON_AddArrayToObject(root, "unexpected");
    for (size_t i = 0; i < scan->count; i++) {
        bool is_known = false;
        for (size_t k = 0; k < known_count; k++) {
            is_known = is_known || known[k].address == scan->addresses[i];
        }
        if (!is_known) {
            cJSON_AddItemToArray(unexpected, cJSON_CreateNumber(scan->addresses[i]));
        }
    }
}

static esp_err_t handle_get_i2c(httpd_req_t *req)
{
    /* Scanning takes a few milliseconds: fine to do live in the request handler. */
    i2c_bus_scan_result_t scan;
    esp_err_t err = i2c_bus_scan(&scan);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Scan failed: %s", esp_err_to_name(err));
        return http_send_error(req, HTTPD_500, esp_err_to_name(err));
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    add_known_devices(root, &scan);
    add_unexpected(root, &scan);

    err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

esp_err_t api_i2c_register(httpd_handle_t server)
{
    static const httpd_uri_t route = {
        .uri = "/api/i2c",
        .method = HTTP_GET,
        .handler = handle_get_i2c,
    };
    return httpd_register_uri_handler(server, &route);
}
