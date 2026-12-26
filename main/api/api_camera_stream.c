#include "api/api_camera_stream.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "hardware/camera.h"
#include "http/http_util.h"

/*
 * MJPEG over HTTP: one response that never ends, made of parts separated by a boundary line.
 * Each part is a complete JPEG; the browser replaces the picture with every part it receives.
 *
 *   Content-Type: multipart/x-mixed-replace;boundary=frame
 *
 *   --frame
 *   Content-Type: image/jpeg
 *   Content-Length: 19234
 *
 *   <JPEG bytes>
 *   --frame
 *   ...
 *
 * With ?format=raw the same bytes are labelled application/octet-stream, for pages that read the
 * stream with fetch(): Safari handles multipart/x-mixed-replace itself and fails the fetch.
 *
 * The response body goes out with chunked transfer encoding (httpd_resp_send_chunk), since its
 * length is unknown.
 *
 * The web server has a single task, so a handler that loops forever would block every other
 * request. Instead the handler takes an "async copy" of the request (it keeps the socket open
 * after the handler returns), and hands it to the stream task through a queue.
 */

static const char *TAG = "api_stream";

#define HTTPD_503 "503 Service Unavailable"

#define BOUNDARY        "frame"
#define STREAM_STACK    4096
#define STREAM_PRIORITY 4 /* below the web server task (5), so other requests are served first */
/* Requests waiting for the stream task. The task always serves the newest one and ends the
 * others, so this only has to absorb a couple of reloads in quick succession. */
#define QUEUE_LENGTH    2

static QueueHandle_t s_requests;
static volatile bool s_active;

/* Ends a stream that was taken over: the final empty chunk closes the response cleanly, the
 * browser keeps showing the last frame and the connection can be reused. */
static void finish(httpd_req_t *req)
{
    httpd_resp_send_chunk(req, NULL, 0);
}

/* True for /api/camera/stream?format=raw */
static bool wants_raw(httpd_req_t *req)
{
    char query[32];
    char format[8];
    return httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
           httpd_query_key_value(query, "format", format, sizeof(format)) == ESP_OK &&
           strcmp(format, "raw") == 0;
}

/* Sends frames until the client goes away, a newer viewer arrives or the camera fails. */
static void stream(httpd_req_t *req)
{
    httpd_resp_set_type(req, wants_raw(req) ? "application/octet-stream"
                                            : "multipart/x-mixed-replace;boundary=" BOUNDARY);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    const int64_t start_us = esp_timer_get_time();
    unsigned frames = 0;
    const char *reason;

    for (;;) {
        if (uxQueueMessagesWaiting(s_requests) > 0) {
            reason = "taken over by a new viewer";
            finish(req);
            break;
        }

        camera_frame_t frame;
        esp_err_t err = camera_capture(&frame); /* keeps the camera running (idle timer) */
        if (err != ESP_OK) {
            reason = "camera error";
            finish(req);
            break;
        }

        char header[96];
        int len = snprintf(header, sizeof(header),
                           "\r\n--" BOUNDARY "\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                           (unsigned)frame.len);
        err = httpd_resp_send_chunk(req, header, len);
        if (err == ESP_OK) {
            /* Straight from the PSRAM frame buffer, like the snapshot. */
            err = httpd_resp_send_chunk(req, (const char *)frame.data, frame.len);
        }
        camera_release(&frame);

        if (err != ESP_OK) {
            /* The client closed the connection, or sending timed out (send_wait_timeout, 5 s).
             * The socket is useless now: ask the server to close it instead of waiting for it
             * to notice. */
            reason = "client gone";
            httpd_sess_trigger_close(req->handle, httpd_req_to_sockfd(req));
            break;
        }
        frames++;
    }

    const unsigned ms = (unsigned)((esp_timer_get_time() - start_us) / 1000);
    const unsigned fps10 = ms ? frames * 10000u / ms : 0; /* frames per second × 10 */
    ESP_LOGI(TAG, "stream ended (%s): %u frames in %u.%u s, %u.%u fps", reason, frames, ms / 1000,
             ms % 1000 / 100, fps10 / 10, fps10 % 10);
}

static void stream_task(void *arg)
{
    for (;;) {
        httpd_req_t *req;
        xQueueReceive(s_requests, &req, portMAX_DELAY);

        ESP_LOGI(TAG, "stream started");
        s_active = true;
        stream(req);
        s_active = false;

        /* Hands the socket back to the server (and frees the copy). Must be called exactly once
         * per async request, or the server eventually runs out of sockets. */
        httpd_req_async_handler_complete(req);
    }
}

static esp_err_t handle_stream(httpd_req_t *req)
{
    if (!camera_available()) {
        return http_send_error(req, HTTPD_503, "camera unavailable");
    }

    httpd_req_t *copy;
    esp_err_t err = httpd_req_async_handler_begin(req, &copy);
    if (err != ESP_OK) {
        return http_send_error(req, HTTPD_500, esp_err_to_name(err));
    }
    /* A running stream sees this queued request and ends itself (see stream()). */
    if (xQueueSend(s_requests, &copy, 0) != pdTRUE) {
        httpd_req_async_handler_complete(copy);
        return http_send_error(req, HTTPD_503, "stream busy, retry");
    }
    return ESP_OK; /* the response is sent by stream_task */
}

bool api_camera_stream_active(void)
{
    return s_active;
}

esp_err_t api_camera_stream_register(httpd_handle_t server)
{
    s_requests = xQueueCreate(QUEUE_LENGTH, sizeof(httpd_req_t *));
    ESP_RETURN_ON_FALSE(s_requests, ESP_ERR_NO_MEM, TAG, "queue");
    ESP_RETURN_ON_FALSE(xTaskCreate(stream_task, "cam_stream", STREAM_STACK, NULL, STREAM_PRIORITY, NULL) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "task");

    static const httpd_uri_t uri = { .uri = "/api/camera/stream", .method = HTTP_GET, .handler = handle_stream };
    return httpd_register_uri_handler(server, &uri);
}
