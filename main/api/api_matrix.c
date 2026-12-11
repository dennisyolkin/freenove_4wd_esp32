#include "api/api_matrix.h"

#include <string.h>

#include "cJSON.h"
#include "esp_log.h"

#include "http/http_util.h"
#include "hardware/led_matrix.h"

static const char *TAG = "api_matrix";

#define HTTPD_503 "503 Service Unavailable"

#define PIXEL_ON  '#'
#define PIXEL_OFF '.'

static esp_err_t send_state(httpd_req_t *req)
{
    uint16_t rows[LED_MATRIX_HEIGHT];
    int brightness;
    led_matrix_get(rows, &brightness);

    cJSON *root = cJSON_CreateObject();
    cJSON *list = cJSON_AddArrayToObject(root, "rows");
    if (!list) {
        cJSON_Delete(root);
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    for (int y = 0; y < LED_MATRIX_HEIGHT; y++) {
        char text[LED_MATRIX_WIDTH + 1];
        for (int x = 0; x < LED_MATRIX_WIDTH; x++) {
            text[x] = (rows[y] & (1u << x)) ? PIXEL_ON : PIXEL_OFF;
        }
        text[LED_MATRIX_WIDTH] = '\0';
        cJSON_AddItemToArray(list, cJSON_CreateString(text));
    }
    cJSON_AddNumberToObject(root, "brightness", brightness);
    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

/* Parse 8 text rows into a picture. Returns NULL on success, or an error message. */
static const char *parse_rows(const cJSON *json, uint16_t rows[LED_MATRIX_HEIGHT])
{
    static const char *const BAD_ROWS = "rows must be 8 strings of 16 characters, '.' = off, '#' = on";
    if (!cJSON_IsArray(json) || cJSON_GetArraySize(json) != LED_MATRIX_HEIGHT) {
        return BAD_ROWS;
    }
    for (int y = 0; y < LED_MATRIX_HEIGHT; y++) {
        const char *text = cJSON_GetStringValue(cJSON_GetArrayItem(json, y));
        if (!text || strlen(text) != LED_MATRIX_WIDTH) {
            return BAD_ROWS;
        }
        rows[y] = 0;
        for (int x = 0; x < LED_MATRIX_WIDTH; x++) {
            if (text[x] == PIXEL_ON) {
                rows[y] |= 1u << x;
            } else if (text[x] != PIXEL_OFF) {
                return BAD_ROWS;
            }
        }
    }
    return NULL;
}

/* Validate everything first, then apply, so a bad request changes nothing. */
static const char *run_command(const cJSON *body)
{
    const cJSON *rows_json = cJSON_GetObjectItemCaseSensitive(body, "rows");
    uint16_t rows[LED_MATRIX_HEIGHT];
    if (rows_json) {
        const char *error = parse_rows(rows_json, rows);
        if (error) {
            return error;
        }
    }

    bool valid = true;
    int brightness = 0;
    bool has_brightness = http_json_int(body, "brightness", 0, LED_MATRIX_BRIGHTNESS_MAX, &brightness, &valid);
    if (!valid) {
        return "brightness must be an integer 0..15";
    }
    if (!rows_json && !has_brightness) {
        return "expected \"rows\" and/or \"brightness\"";
    }

    if (has_brightness && led_matrix_set_brightness(brightness) != ESP_OK) {
        return "matrix command failed";
    }
    if (rows_json && led_matrix_show(rows) != ESP_OK) {
        return "matrix command failed";
    }
    return NULL;
}

static esp_err_t handle_get(httpd_req_t *req)
{
    if (!led_matrix_ready()) {
        return http_send_error(req, HTTPD_503, "LED matrix unavailable (VK16K33 not found)");
    }
    return send_state(req);
}

static esp_err_t handle_post(httpd_req_t *req)
{
    if (!led_matrix_ready()) {
        return http_send_error(req, HTTPD_503, "LED matrix unavailable (VK16K33 not found)");
    }

    cJSON *body;
    if (http_read_json(req, &body) != ESP_OK) {
        return ESP_OK; /* error response already sent */
    }
    const char *error = run_command(body);
    cJSON_Delete(body);

    if (error) {
        ESP_LOGW(TAG, "Rejected: %s", error);
        return http_send_error(req, HTTPD_400, error);
    }
    return send_state(req);
}

esp_err_t api_matrix_register(httpd_handle_t server)
{
    static const httpd_uri_t routes[] = {
        { .uri = "/api/matrix", .method = HTTP_GET, .handler = handle_get },
        { .uri = "/api/matrix", .method = HTTP_POST, .handler = handle_post },
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
        esp_err_t err = httpd_register_uri_handler(server, &routes[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
