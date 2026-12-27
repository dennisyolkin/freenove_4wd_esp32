#include "api/api_drive.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"

#include "hardware/buzzer.h"
#include "hardware/distance_monitor.h"
#include "hardware/motors.h"
#include "hardware/servos.h"
#include "http/http_util.h"
#include "net/wifi.h"

/*
 * Everything here runs in the web server's task (messages, new connections and closed ones), one
 * at a time, so the state below needs no lock.
 */

static const char *TAG = "api_drive";

/* The page repeats its command every 100 ms while driving. This bridges a few slow round trips,
 * and still stops the car soon after the connection breaks. */
#define COMMAND_MS          500
#define HORN_HZ             1000
#define MAX_MESSAGE         80      /* longest message accepted, in bytes */

#define NO_DRIVER           -1

static int s_driver = NO_DRIVER;    /* socket of the page that may drive */

static bool s_horn;                 /* the driver sounded the horn and didn't end it yet */

static void stop_horn(void)
{
    if (s_horn) { /* otherwise leave the buzzer alone: it may be playing something else */
        s_horn = false;
        buzzer_stop();
    }
}

/* The driver is gone or replaced. */
static void stop_all(void)
{
    if (motors_ready()) {
        motors_stop();
    }
    stop_horn();
}

static esp_err_t send_text(httpd_req_t *req, char *text)
{
    httpd_ws_frame_t frame = {
        .type = HTTPD_WS_TYPE_TEXT,
        .payload = (uint8_t *)text,
        .len = strlen(text),
    };
    return httpd_ws_send_frame(req, &frame);
}

/* Append the distance to an answer: in mm, null without an echo, left out while there is no reading. */
static void append_distance(char *text, size_t size)
{
    distance_reading_t reading;
    if (distance_monitor_get(&reading, 0) != ESP_OK) { /* never waits: that would delay driving */
        return;
    }
    size_t used = strlen(text);
    if (reading.found) {
        snprintf(text + used, size - used, ",\"distance_mm\":%d", reading.distance_mm);
    } else {
        snprintf(text + used, size - used, ",\"distance_mm\":null");
    }
}

/* Answer with the car's state, or with `error` if it isn't NULL. */
static esp_err_t send_answer(httpd_req_t *req, const char *error)
{
    char text[128];
    if (error) {
        snprintf(text, sizeof(text), "{\"error\":\"%s\"}", error);
    } else {
        int speeds[MOTOR_COUNT];
        motors_get_speeds(speeds);
        servo_info_t pan, tilt;
        servos_get_info(SERVO_PAN, &pan);
        servos_get_info(SERVO_TILT, &tilt);
        snprintf(text, sizeof(text), "{\"left\":%d,\"right\":%d,\"pan\":%d,\"tilt\":%d",
                 speeds[MOTOR_M1], speeds[MOTOR_M3], pan.angle_deg, tilt.angle_deg);
        append_distance(text, sizeof(text) - 1);
        strcat(text, "}"); /* fits: append_distance() left room for it */
    }
    return send_text(req, text);
}

/* Read a head angle from a message; false if it isn't there. Clears `*valid` if it is out of range. */
static bool read_angle(const cJSON *message, servo_id_t servo, int *angle, bool *valid)
{
    servo_info_t info;
    servos_get_info(servo, &info);
    return http_json_int(message, info.name, info.min_deg, info.max_deg, angle, valid);
}

/*
 * Run the commands in a message; driving, the head and the horn are independent of each other.
 * Returns NULL on success, or an error message. An invalid message changes nothing.
 */
static const char *run_message(const cJSON *message)
{
    if (!cJSON_IsObject(message)) {
        return "message must be a JSON object";
    }
    bool valid = true;
    int left = 0, right = 0;
    bool has_left = http_json_int(message, "left", -MOTORS_SPEED_MAX, MOTORS_SPEED_MAX, &left, &valid);
    bool has_right = http_json_int(message, "right", -MOTORS_SPEED_MAX, MOTORS_SPEED_MAX, &right, &valid);
    if (!valid || has_left != has_right) {
        return "left and right must both be integers -100..100";
    }
    int pan = 0, tilt = 0;
    bool has_pan = read_angle(message, SERVO_PAN, &pan, &valid);
    bool has_tilt = read_angle(message, SERVO_TILT, &tilt, &valid);
    if (!valid) {
        return "pan and tilt must be integers within the servo's limits";
    }
    const cJSON *horn = cJSON_GetObjectItemCaseSensitive(message, "horn");
    if (horn && !cJSON_IsBool(horn)) {
        return "horn must be true or false";
    }

    if (cJSON_IsFalse(horn)) {
        stop_horn();
    } else if (horn) {
        if (buzzer_hold(HORN_HZ, COMMAND_MS) != ESP_OK) {
            return "buzzer unavailable";
        }
        s_horn = true;
    }

    if (has_left) {
        if (!motors_ready()) {
            return "motors unavailable (PCA9685 not found)";
        }
        esp_err_t err = motors_set_sides(left, right, COMMAND_MS);
        if (err == ESP_ERR_NOT_ALLOWED) {
            return "battery empty, motors blocked";
        }
        if (err != ESP_OK) {
            return "motor command failed";
        }
    }
    if (has_pan || has_tilt) {
        if (!servos_ready()) {
            return "servos unavailable (PCA9685 not found)";
        }
        if ((has_pan && servos_set(SERVO_PAN, pan) != ESP_OK) ||
            (has_tilt && servos_set(SERVO_TILT, tilt) != ESP_OK)) {
            return "servo command failed";
        }
    }
    return NULL;
}

/* Called for each message. Returning an error closes the connection, which stops the car. */
static esp_err_t handle_message(httpd_req_t *req)
{
    if (req->method == HTTP_GET) {
        /* An ordinary request; a WebSocket handshake is answered by the server itself. */
        return http_send_error(req, "426 Upgrade Required", "this address needs a WebSocket");
    }

    char text[MAX_MESSAGE + 1];
    httpd_ws_frame_t frame = { .payload = (uint8_t *)text };
    esp_err_t err = httpd_ws_recv_frame(req, &frame, MAX_MESSAGE); /* fails if it is longer */
    if (err != ESP_OK) {
        return err;
    }
    if (frame.type == HTTPD_WS_TYPE_PONG) {
        return ESP_OK;
    }
    if (frame.type != HTTPD_WS_TYPE_TEXT || !frame.final) {
        ESP_LOGW(TAG, "Unexpected frame, closing");
        return ESP_FAIL;
    }
    if (httpd_req_to_sockfd(req) != s_driver) {
        return ESP_OK; /* sent before this page learned that it was replaced */
    }
    text[frame.len] = '\0';

    cJSON *message = cJSON_Parse(text);
    const char *error = run_message(message);
    cJSON_Delete(message); /* NULL-safe */
    if (error) {
        ESP_LOGW(TAG, "Rejected: %s", error);
    }
    return send_answer(req, error);
}

/* Called by the server when a session ends, for whatever reason. */
static void on_session_end(void *ctx)
{
    if ((int)(intptr_t)ctx == s_driver) {
        s_driver = NO_DRIVER;
        stop_all();
        wifi_set_low_latency(false);
        ESP_LOGI(TAG, "Driver left");
    }
}

/*
 * Tell the old driver that it was replaced; its page then closes the connection. (Not a close frame
 * with a code: the server answers the browser's reply to it with a second close frame, which
 * browsers treat as an error, and the code is lost.)
 */
static void dismiss_driver(httpd_handle_t server)
{
    static char text[] = "{\"taken_over\":true}";
    httpd_ws_frame_t frame = {
        .type = HTTPD_WS_TYPE_TEXT,
        .payload = (uint8_t *)text,
        .len = strlen(text),
    };
    httpd_ws_send_frame_async(server, s_driver, &frame);
}

/*
 * Browsers let any website open a WebSocket to any address, including this car, but they always
 * say which site it was in the Origin header. Accept only the car's own page. (Other programs may
 * send no Origin; they aren't what this protects against.) Host is checked for the same reason as in
 * every other request, see http_is_own_host().
 */
static esp_err_t before_handshake(httpd_req_t *req)
{
    if (http_is_own_host(req) && http_is_same_origin(req)) {
        return ESP_OK;
    }
    ESP_LOGW(TAG, "Refused a connection from another website");
    http_send_error(req, "403 Forbidden", "only the car's own page may connect");
    return ESP_FAIL;
}

static esp_err_t after_handshake(httpd_req_t *req)
{
    if (s_driver != NO_DRIVER) {
        ESP_LOGI(TAG, "New driver takes over");
        stop_all();
        dismiss_driver(req->handle);
    } else {
        ESP_LOGI(TAG, "Driver connected");
    }
    s_driver = httpd_req_to_sockfd(req);
    /* Otherwise some commands would arrive after the previous one expired, and the car stutter. */
    wifi_set_low_latency(true);

    /* The session context is only used to learn when this connection ends. */
    req->sess_ctx = (void *)(intptr_t)s_driver;
    req->free_ctx = on_session_end;
    return ESP_OK;
}

esp_err_t api_drive_register(httpd_handle_t server)
{
    static const httpd_uri_t route = {
        .uri = "/api/drive",
        .method = HTTP_GET,
        .handler = handle_message,
        .is_websocket = true,
        .ws_pre_handshake_cb = before_handshake,
        .ws_post_handshake_cb = after_handshake,
    };
    return httpd_register_uri_handler(server, &route);
}
