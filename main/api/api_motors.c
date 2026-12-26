#include "api/api_motors.h"

#include <string.h>

#include "cJSON.h"
#include "esp_log.h"

#include "http/http_util.h"
#include "hardware/motors.h"

static const char *TAG = "api_motors";

#define HTTPD_503 "503 Service Unavailable"

static const char *const WHEEL_NAMES[MOTOR_COUNT] = { "m1", "m2", "m3", "m4" };

/* Answer with the motors' current state: {"wheels": [m1, m2, m3, m4]} */
static esp_err_t send_state(httpd_req_t *req)
{
    int speeds[MOTOR_COUNT];
    motors_get_speeds(speeds);

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    cJSON_AddItemToObject(root, "wheels", cJSON_CreateIntArray(speeds, MOTOR_COUNT));
    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

static bool parse_wheel(const cJSON *body, motor_id_t *wheel)
{
    const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(body, "wheel"));
    if (!name) {
        return false;
    }
    for (int i = 0; i < MOTOR_COUNT; i++) {
        if (strcmp(name, WHEEL_NAMES[i]) == 0) {
            *wheel = i;
            return true;
        }
    }
    return false;
}

/* Turn the result of a motor command into an error message and HTTP status; NULL on success. */
static const char *check_result(esp_err_t err, const char **status)
{
    if (err == ESP_OK) {
        return NULL;
    }
    if (err == ESP_ERR_NOT_ALLOWED) {
        *status = HTTPD_503;
        return "battery empty, motors blocked";
    }
    *status = HTTPD_500;
    return "motor command failed";
}

/*
 * Validate the body and run the command. Returns NULL on success, or an error message;
 * `*status` is then the HTTP status to send with it.
 */
static const char *run_command(const cJSON *body, const char **status)
{
    *status = HTTPD_400;
    bool valid = true;
    int duration_ms = MOTORS_DURATION_DEFAULT_MS;
    http_json_int(body, "duration_ms", 1, MOTORS_DURATION_MAX_MS, &duration_ms, &valid);
    if (!valid) {
        return "duration_ms must be an integer 1..5000";
    }

    int left = 0, right = 0, speed = 0;
    bool has_left = http_json_int(body, "left", -MOTORS_SPEED_MAX, MOTORS_SPEED_MAX, &left, &valid);
    bool has_right = http_json_int(body, "right", -MOTORS_SPEED_MAX, MOTORS_SPEED_MAX, &right, &valid);
    bool has_speed = http_json_int(body, "speed", -MOTORS_SPEED_MAX, MOTORS_SPEED_MAX, &speed, &valid);
    bool has_wheel = cJSON_HasObjectItem(body, "wheel");
    if (!valid) {
        return "left, right and speed must be integers -100..100";
    }

    if (has_left && has_right && !has_wheel && !has_speed) {
        return check_result(motors_set_sides(left, right, duration_ms), status);
    }
    if (has_wheel && has_speed && !has_left && !has_right) {
        motor_id_t wheel;
        if (!parse_wheel(body, &wheel)) {
            return "wheel must be one of m1, m2, m3, m4";
        }
        return check_result(motors_set_wheel(wheel, speed, duration_ms), status);
    }
    return "expected {\"left\", \"right\"} or {\"wheel\", \"speed\"}";
}

static esp_err_t handle_post_motors(httpd_req_t *req)
{
    if (!motors_ready()) {
        return http_send_error(req, HTTPD_503, "motors unavailable (PCA9685 not found)");
    }

    cJSON *body;
    if (http_read_json(req, &body) != ESP_OK) {
        return ESP_OK; /* error response already sent */
    }
    const char *status;
    const char *error = run_command(body, &status);
    cJSON_Delete(body);

    if (error) {
        ESP_LOGW(TAG, "Rejected: %s", error);
        return http_send_error(req, status, error);
    }
    return send_state(req);
}

static esp_err_t handle_post_stop(httpd_req_t *req)
{
    if (!motors_ready()) {
        return http_send_error(req, HTTPD_503, "motors unavailable (PCA9685 not found)");
    }
    if (motors_stop() != ESP_OK) {
        return http_send_error(req, HTTPD_500, "stop failed");
    }
    return send_state(req);
}

esp_err_t api_motors_register(httpd_handle_t server)
{
    static const httpd_uri_t routes[] = {
        { .uri = "/api/motors", .method = HTTP_POST, .handler = handle_post_motors },
        { .uri = "/api/motors/stop", .method = HTTP_POST, .handler = handle_post_stop },
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
        esp_err_t err = httpd_register_uri_handler(server, &routes[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
