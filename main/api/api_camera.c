#include "api/api_camera.h"

#include "cJSON.h"
#include "esp_check.h"

#include "api/api_camera_snapshot.h"
#include "api/api_camera_stream.h"
#include "hardware/camera.h"
#include "http/http_util.h"

static const char *TAG = "api_camera";

#define HTTPD_503 "503 Service Unavailable"

static esp_err_t handle_info(httpd_req_t *req)
{
    camera_info_t info;
    if (camera_get_info(&info) != ESP_OK) {
        return http_send_error(req, HTTPD_503, "camera unavailable");
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    cJSON_AddStringToObject(root, "sensor", info.sensor);
    cJSON_AddBoolToObject(root, "running", info.running);
    cJSON_AddBoolToObject(root, "streaming", api_camera_stream_active());
    cJSON_AddNumberToObject(root, "width", info.width);
    cJSON_AddNumberToObject(root, "height", info.height);
    cJSON_AddNumberToObject(root, "jpeg_quality", info.jpeg_quality);
    cJSON_AddBoolToObject(root, "vflip", info.vflip);
    cJSON_AddBoolToObject(root, "hmirror", info.hmirror);
    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

esp_err_t api_camera_register(httpd_handle_t server)
{
    ESP_RETURN_ON_ERROR(http_register_get(server, "/api/camera", handle_info), TAG, "register /api/camera");
    ESP_RETURN_ON_ERROR(api_camera_snapshot_register(server), TAG, "register /api/camera.jpg");
    return api_camera_stream_register(server);
}
