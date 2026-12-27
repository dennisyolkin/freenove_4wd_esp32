#include "api/api_leds.h"

#include "cJSON.h"
#include "esp_check.h"
#include "esp_log.h"

#include "board.h"
#include "hardware/leds.h"
#include "http/http_util.h"

static const char *TAG = "api_leds";

#define HTTPD_503 "503 Service Unavailable"

static esp_err_t send_state(httpd_req_t *req)
{
    leds_rgb_t colors[LEDS_COUNT];
    int brightness;
    leds_get(colors, &brightness);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "brightness", brightness);
    cJSON *list = cJSON_AddArrayToObject(root, "leds");
    if (!list) {
        cJSON_Delete(root);
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    for (int i = 0; i < LEDS_COUNT; i++) {
        const int rgb[3] = { colors[i].r, colors[i].g, colors[i].b };
        cJSON_AddItemToArray(list, cJSON_CreateIntArray(rgb, 3));
    }
    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

/* [r, g, b] with each 0..255. */
static bool parse_rgb(const cJSON *item, leds_rgb_t *out)
{
    int c[3];
    if (!cJSON_IsArray(item) || cJSON_GetArraySize(item) != 3) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        if (!http_json_to_int(cJSON_GetArrayItem(item, i), 0, 255, &c[i])) {
            return false;
        }
    }
    *out = (leds_rgb_t){ .r = c[0], .g = c[1], .b = c[2] };
    return true;
}

/* Validate the whole body first; nothing is changed if any part is wrong. */
static const char *parse_body(const cJSON *body, leds_rgb_t colors[LEDS_COUNT], bool *has_colors, int *brightness)
{
    const cJSON *color = cJSON_GetObjectItemCaseSensitive(body, "color");
    const cJSON *leds = cJSON_GetObjectItemCaseSensitive(body, "leds");
    bool valid = true;
    bool has_brightness = http_json_int(body, "brightness", 0, BOARD_LEDS_BRIGHTNESS_MAX, brightness, &valid);

    if (!valid) {
        return "brightness must be an integer 0..128";
    }
    if (color && leds) {
        return "give either \"color\" or \"leds\", not both";
    }
    *has_colors = color || leds;
    if (!*has_colors && !has_brightness) {
        return "expected \"color\", \"leds\" and/or \"brightness\"";
    }
    if (!has_brightness) {
        *brightness = -1; /* keep */
    }
    if (color) {
        leds_rgb_t rgb;
        if (!parse_rgb(color, &rgb)) {
            return "color must be [r, g, b] with integers 0..255";
        }
        for (int i = 0; i < LEDS_COUNT; i++) {
            colors[i] = rgb;
        }
    }
    if (leds) {
        if (!cJSON_IsArray(leds) || cJSON_GetArraySize(leds) != LEDS_COUNT) {
            return "leds must be an array of 12 [r, g, b] colours";
        }
        for (int i = 0; i < LEDS_COUNT; i++) {
            if (!parse_rgb(cJSON_GetArrayItem(leds, i), &colors[i])) {
                return "each led must be [r, g, b] with integers 0..255";
            }
        }
    }
    return NULL;
}

static esp_err_t handle_get(httpd_req_t *req)
{
    if (!leds_ready()) {
        return http_send_error(req, HTTPD_503, "LEDs unavailable");
    }
    return send_state(req);
}

static esp_err_t handle_post(httpd_req_t *req)
{
    if (!leds_ready()) {
        return http_send_error(req, HTTPD_503, "LEDs unavailable");
    }
    cJSON *body;
    if (http_read_json(req, &body) != ESP_OK) {
        return ESP_OK; /* error response already sent */
    }
    leds_rgb_t colors[LEDS_COUNT];
    bool has_colors = false;
    int brightness = -1;
    const char *error = parse_body(body, colors, &has_colors, &brightness);
    cJSON_Delete(body);
    if (error) {
        ESP_LOGW(TAG, "Rejected: %s", error);
        return http_send_error(req, HTTPD_400, error);
    }
    if (leds_set(has_colors ? colors : NULL, brightness) != ESP_OK) {
        return http_send_error(req, HTTPD_500, "LED update failed");
    }
    return send_state(req);
}

static esp_err_t handle_off(httpd_req_t *req)
{
    if (!leds_ready()) {
        return http_send_error(req, HTTPD_503, "LEDs unavailable");
    }
    const leds_rgb_t off[LEDS_COUNT] = { 0 };
    if (leds_set(off, -1) != ESP_OK) {
        return http_send_error(req, HTTPD_500, "LED update failed");
    }
    return send_state(req);
}

esp_err_t api_leds_register(httpd_handle_t server)
{
    static const httpd_uri_t get_route = { .uri = "/api/leds", .method = HTTP_GET, .handler = handle_get };
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &get_route), TAG, "register /api/leds");
    ESP_RETURN_ON_ERROR(http_register_command(server, "/api/leds", handle_post),
                        TAG, "register /api/leds");
    ESP_RETURN_ON_ERROR(http_register_command(server, "/api/leds/off", handle_off),
                        TAG, "register /api/leds/off");
    return ESP_OK;
}
