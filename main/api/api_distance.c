#include "api/api_distance.h"

#include "cJSON.h"

#include "hardware/distance_monitor.h"
#include "hardware/ultrasonic.h"
#include "http/http_util.h"

#define HTTPD_503 "503 Service Unavailable"
#define FIRST_READING_MS 300     /* the first request after a pause waits for one ping */

static esp_err_t handle_get(httpd_req_t *req)
{
    if (!ultrasonic_ready()) {
        return http_send_error(req, HTTPD_503, "ultrasonic sensor unavailable");
    }

    distance_reading_t reading;
    esp_err_t err = distance_monitor_get(&reading, FIRST_READING_MS);
    if (err != ESP_OK) {
        return http_send_error(req, HTTPD_500, esp_err_to_name(err));
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    if (reading.found) {
        cJSON_AddNumberToObject(root, "distance_mm", reading.distance_mm);
    } else {
        cJSON_AddNullToObject(root, "distance_mm");
    }
    err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

esp_err_t api_distance_register(httpd_handle_t server)
{
    static const httpd_uri_t route = { .uri = "/api/distance", .method = HTTP_GET, .handler = handle_get };
    return httpd_register_uri_handler(server, &route);
}
