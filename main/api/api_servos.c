#include "api/api_servos.h"

#include <stdio.h>

#include "cJSON.h"
#include "esp_log.h"

#include "http/http_util.h"
#include "hardware/servos.h"

static const char *TAG = "api_servos";

#define HTTPD_503 "503 Service Unavailable"

static esp_err_t send_state(httpd_req_t *req)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *list = cJSON_AddArrayToObject(root, "servos");
    if (!list) {
        cJSON_Delete(root);
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    for (int i = 0; i < SERVO_COUNT; i++) {
        servo_info_t info;
        servos_get_info(i, &info);
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "name", info.name);
        cJSON_AddNumberToObject(item, "angle", info.angle_deg);
        cJSON_AddNumberToObject(item, "min", info.min_deg);
        cJSON_AddNumberToObject(item, "max", info.max_deg);
        cJSON_AddItemToArray(list, item);
    }
    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t handle_get(httpd_req_t *req)
{
    if (!servos_ready()) {
        return http_send_error(req, HTTPD_503, "servos unavailable (PCA9685 not found)");
    }
    return send_state(req);
}

static esp_err_t handle_post(httpd_req_t *req)
{
    if (!servos_ready()) {
        return http_send_error(req, HTTPD_503, "servos unavailable (PCA9685 not found)");
    }

    cJSON *body;
    if (http_read_json(req, &body) != ESP_OK) {
        return ESP_OK; /* error response already sent */
    }

    servo_id_t servo;
    bool found = servos_find(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(body, "servo")), &servo);
    servo_info_t info = { 0 };
    if (found) {
        servos_get_info(servo, &info);
    }
    bool valid = true;
    int angle = 0;
    bool has_angle = found && http_json_int(body, "angle", info.min_deg, info.max_deg, &angle, &valid);
    cJSON_Delete(body);

    if (!found) {
        return http_send_error(req, HTTPD_400, "servo must be \"pan\" or \"tilt\"");
    }
    if (!has_angle || !valid) {
        char msg[64];
        snprintf(msg, sizeof(msg), "%s angle must be an integer %d..%d", info.name, info.min_deg, info.max_deg);
        ESP_LOGW(TAG, "Rejected: %s", msg);
        return http_send_error(req, HTTPD_400, msg);
    }
    if (servos_set(servo, angle) != ESP_OK) {
        return http_send_error(req, HTTPD_500, "servo command failed");
    }
    return send_state(req);
}

esp_err_t api_servos_register(httpd_handle_t server)
{
    static const httpd_uri_t routes[] = {
        { .uri = "/api/servos", .method = HTTP_GET, .handler = handle_get },
        { .uri = "/api/servos", .method = HTTP_POST, .handler = handle_post },
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
        esp_err_t err = httpd_register_uri_handler(server, &routes[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
