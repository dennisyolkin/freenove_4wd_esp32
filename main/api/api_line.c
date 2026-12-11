#include "api/api_line.h"

#include "cJSON.h"

#include "http/http_util.h"
#include "hardware/line_sensor.h"

#define HTTPD_503 "503 Service Unavailable"

static esp_err_t handle_get(httpd_req_t *req)
{
    if (!line_sensor_ready()) {
        return http_send_error(req, HTTPD_503, "line sensor unavailable (PCF8574 not found)");
    }

    line_sensor_state_t state;
    esp_err_t err = line_sensor_read(&state);
    if (err != ESP_OK) {
        return http_send_error(req, HTTPD_500, esp_err_to_name(err));
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    cJSON_AddBoolToObject(root, "left", state.left);
    cJSON_AddBoolToObject(root, "middle", state.middle);
    cJSON_AddBoolToObject(root, "right", state.right);
    err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

esp_err_t api_line_register(httpd_handle_t server)
{
    static const httpd_uri_t route = { .uri = "/api/line", .method = HTTP_GET, .handler = handle_get };
    return httpd_register_uri_handler(server, &route);
}
