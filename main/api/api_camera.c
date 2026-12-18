#include "api/api_camera.h"

#include "cJSON.h"
#include "esp_check.h"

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

static esp_err_t handle_snapshot(httpd_req_t *req)
{
    if (!camera_available()) {
        return http_send_error(req, HTTPD_503, "camera unavailable");
    }

    camera_frame_t frame;
    esp_err_t err = camera_capture(&frame); /* starts the camera first if it is stopped */
    if (err != ESP_OK) {
        return http_send_error(req, HTTPD_500, esp_err_to_name(err));
    }

    /* The JPEG is sent straight from the PSRAM frame buffer (no copy), which is why the frame
     * is only released after httpd_resp_send() has handed all bytes to the TCP stack. */
    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    err = httpd_resp_send(req, (const char *)frame.data, frame.len);
    camera_release(&frame);
    return err;
}

esp_err_t api_camera_register(httpd_handle_t server)
{
    static const httpd_uri_t info = { .uri = "/api/camera", .method = HTTP_GET, .handler = handle_info };
    static const httpd_uri_t snapshot = {
        .uri = "/api/camera.jpg", .method = HTTP_GET, .handler = handle_snapshot
    };
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &info), TAG, "register /api/camera");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &snapshot), TAG, "register /api/camera.jpg");
    return api_camera_stream_register(server);
}
