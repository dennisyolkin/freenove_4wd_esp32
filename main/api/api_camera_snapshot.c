#include "api/api_camera_snapshot.h"

#include <stdint.h>
#include <string.h>

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "hardware/camera.h"
#include "http/http_util.h"

/*
 * Taking a picture can take a second (starting the camera), and sending it several more (a client
 * that stops reading). The web server has a single task, so as for the live stream, the handler
 * only passes an "async copy" of the request to a task of its own; see api_camera_stream.c.
 */

static const char *TAG = "api_snapshot";

#define HTTPD_503 "503 Service Unavailable"

#define SNAPSHOT_STACK      4096
#define SNAPSHOT_PRIORITY   4   /* below the web server task (5), so other requests are served first */
#define QUEUE_LENGTH        2   /* requests waiting while another one is served */

static QueueHandle_t s_requests;

typedef struct {
    uint8_t *data;  /* in PSRAM, free() it */
    size_t len;
} picture_t;

/*
 * Take a picture and copy it out of the camera's frame buffer. There are only two of those: a slow
 * client would keep one from the live stream, and keep the camera from pausing or stopping.
 */
static esp_err_t take_picture(picture_t *picture)
{
    camera_frame_t frame;
    ESP_RETURN_ON_ERROR(camera_capture(&frame), TAG, "capture"); /* starts the camera if it is stopped */

    esp_err_t err = ESP_ERR_NO_MEM;
    picture->data = heap_caps_malloc(frame.len, MALLOC_CAP_SPIRAM);
    if (picture->data) {
        memcpy(picture->data, frame.data, frame.len);
        picture->len = frame.len;
        err = ESP_OK;
    }
    camera_release(&frame);
    return err;
}

static esp_err_t send_picture(httpd_req_t *req, const picture_t *picture)
{
    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, (const char *)picture->data, picture->len);
}

static void serve(httpd_req_t *req)
{
    picture_t picture;
    esp_err_t err = take_picture(&picture);
    if (err != ESP_OK) {
        err = http_send_error(req, HTTPD_500, esp_err_to_name(err));
    } else {
        err = send_picture(req, &picture);
        free(picture.data);
    }
    if (err != ESP_OK) {
        /* The client is gone or stopped reading. An ordinary handler would return the error to make
         * the server close the connection; here we have to ask for it. */
        ESP_LOGW(TAG, "Not sent: %s", esp_err_to_name(err));
        httpd_sess_trigger_close(req->handle, httpd_req_to_sockfd(req));
    }
}

static void snapshot_task(void *arg)
{
    for (;;) {
        httpd_req_t *req;
        xQueueReceive(s_requests, &req, portMAX_DELAY);
        serve(req);
        /* Hands the connection back to the server and frees the copy: exactly once per request. */
        httpd_req_async_handler_complete(req);
    }
}

static esp_err_t handle_snapshot(httpd_req_t *req)
{
    if (!camera_available()) {
        return http_send_error(req, HTTPD_503, "camera unavailable");
    }

    httpd_req_t *copy;
    esp_err_t err = httpd_req_async_handler_begin(req, &copy);
    if (err != ESP_OK) {
        return http_send_error(req, HTTPD_500, esp_err_to_name(err));
    }
    if (xQueueSend(s_requests, &copy, 0) != pdTRUE) {
        httpd_req_async_handler_complete(copy);
        return http_send_error(req, HTTPD_503, "too many snapshots at once, retry");
    }
    return ESP_OK; /* the response is sent by snapshot_task */
}

esp_err_t api_camera_snapshot_register(httpd_handle_t server)
{
    s_requests = xQueueCreate(QUEUE_LENGTH, sizeof(httpd_req_t *));
    ESP_RETURN_ON_FALSE(s_requests, ESP_ERR_NO_MEM, TAG, "queue");
    ESP_RETURN_ON_FALSE(xTaskCreate(snapshot_task, "cam_snapshot", SNAPSHOT_STACK, NULL, SNAPSHOT_PRIORITY,
                                    NULL) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "task");

    return http_register_get(server, "/api/camera.jpg", handle_snapshot);
}
