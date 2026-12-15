#include "api/api_light.h"

#include "cJSON.h"

#include "hardware/light_sensor.h"
#include "http/http_util.h"

#define HTTPD_503 "503 Service Unavailable"

static esp_err_t handle_get(httpd_req_t *req)
{
    if (!light_sensor_ready()) {
        return http_send_error(req, HTTPD_503, "light sensor unavailable");
    }

    light_reading_t reading;
    esp_err_t err = light_sensor_read(&reading);
    if (err != ESP_OK) {
        return http_send_error(req, HTTPD_500, esp_err_to_name(err));
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    cJSON_AddNumberToObject(root, "voltage_mv", reading.voltage_mv);
    cJSON_AddNumberToObject(root, "balance", reading.balance);
    err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

esp_err_t api_light_register(httpd_handle_t server)
{
    static const httpd_uri_t route = { .uri = "/api/light", .method = HTTP_GET, .handler = handle_get };
    return httpd_register_uri_handler(server, &route);
}
