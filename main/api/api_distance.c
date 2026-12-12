#include "api/api_distance.h"

#include "cJSON.h"

#include "hardware/ultrasonic.h"
#include "http/http_util.h"

#define HTTPD_503 "503 Service Unavailable"
#define PINGS_PER_REQUEST 3

static esp_err_t handle_get(httpd_req_t *req)
{
    if (!ultrasonic_ready()) {
        return http_send_error(req, HTTPD_503, "ultrasonic sensor unavailable");
    }

    int distance_mm;
    bool found;
    esp_err_t err = ultrasonic_measure_median_mm(PINGS_PER_REQUEST, &distance_mm, &found);
    if (err != ESP_OK) {
        return http_send_error(req, HTTPD_500, esp_err_to_name(err));
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    if (found) {
        cJSON_AddNumberToObject(root, "distance_mm", distance_mm);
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
