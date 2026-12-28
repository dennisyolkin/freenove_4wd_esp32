#include "api/api_firmware.h"

#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "http/http_util.h"
#include "system/firmware_update.h"

static const char *TAG = "api_firmware";

#define CHUNK_SIZE         4096 /* one flash sector: each write erases exactly one */
#define MAX_RECV_TIMEOUTS  2    /* in a row, 5 s each */
#define RESTART_DELAY_MS   500  /* lets the answer leave first */

/* Read exactly `len` bytes of the body, which arrive in small pieces. */
static esp_err_t receive(httpd_req_t *req, char *buf, size_t len)
{
    size_t got = 0;
    int timeouts = 0;
    while (got < len) {
        int n = httpd_req_recv(req, buf + got, len - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts <= MAX_RECV_TIMEOUTS) {
            continue;
        }
        if (n <= 0) {
            return ESP_FAIL; /* the sender is gone */
        }
        timeouts = 0;
        got += n;
    }
    return ESP_OK;
}

/* Receive the image and write it, after its first `len` bytes, which are in `buf` already. */
static esp_err_t copy_to_flash(httpd_req_t *req, char *buf, size_t len)
{
    size_t left = req->content_len - len;
    for (;;) {
        ESP_RETURN_ON_ERROR(firmware_write(buf, len), TAG, "write");
        if (left == 0) {
            return ESP_OK;
        }
        len = left < CHUNK_SIZE ? left : CHUNK_SIZE;
        ESP_RETURN_ON_ERROR(receive(req, buf, len), TAG, "upload broke off, %u bytes missing", (unsigned)left);
        left -= len;
    }
}

static esp_err_t send_version(httpd_req_t *req)
{
    esp_app_desc_t app;
    ESP_RETURN_ON_ERROR(esp_ota_get_partition_description(esp_ota_get_boot_partition(), &app), TAG, "describe");
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "version", app.version);
    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t install(httpd_req_t *req, char *buf)
{
    size_t len = req->content_len < CHUNK_SIZE ? req->content_len : CHUNK_SIZE;
    if (receive(req, buf, len) != ESP_OK) {
        return ESP_FAIL; /* closes the connection */
    }
    /* Before anything is erased. The signature can only be checked at the end. */
    const char *problem = firmware_check_header(buf, len);
    if (problem) {
        return http_send_error(req, HTTPD_400, problem);
    }

    if (firmware_begin() != ESP_OK) {
        return http_send_error(req, HTTPD_500, "could not start the update");
    }
    if (copy_to_flash(req, buf, len) != ESP_OK) {
        firmware_abort();
        return ESP_FAIL;
    }
    esp_err_t err = firmware_finish();
    if (err == ESP_ERR_OTA_VALIDATE_FAILED) {
        return http_send_error(req, HTTPD_400, "the file is damaged or not signed with this car's key");
    }
    if (err != ESP_OK) {
        return http_send_error(req, HTTPD_500, "could not finish the update");
    }

    send_version(req);
    ESP_LOGW(TAG, "Restarting into the new version");
    vTaskDelay(pdMS_TO_TICKS(RESTART_DELAY_MS));
    esp_restart();
}

static esp_err_t handle_post(httpd_req_t *req)
{
    if (!firmware_confirmed()) {
        return http_send_error(req, "409 Conflict", "the running version is not confirmed yet, try again");
    }
    if (req->content_len > firmware_max_size()) {
        return http_send_error(req, "413 Content Too Large", "the file is too big");
    }
    char *buf = malloc(CHUNK_SIZE); /* the task's stack is too small for this */
    if (!buf) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    esp_err_t err = install(req, buf);
    free(buf);
    return err;
}

esp_err_t api_firmware_register(httpd_handle_t server)
{
    return http_register_command(server, "/api/firmware", handle_post);
}
