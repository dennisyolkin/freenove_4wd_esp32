#include "api/api_buzzer.h"

#include "cJSON.h"
#include "esp_log.h"

#include "hardware/buzzer.h"
#include "http/http_util.h"

static const char *TAG = "api_buzzer";

#define HTTPD_503 "503 Service Unavailable"

static esp_err_t send_state(httpd_req_t *req)
{
    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    cJSON_AddBoolToObject(root, "playing", buzzer_playing());
    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

/* Parse [[freq, ms], ...] into notes. Returns NULL on success, or an error message. */
static const char *parse_notes(const cJSON *json, buzzer_note_t *notes, size_t *count)
{
    if (!cJSON_IsArray(json)) {
        return "notes must be an array of [freq_hz, duration_ms]";
    }
    int n = cJSON_GetArraySize(json);
    if (n < 1 || n > BUZZER_MAX_NOTES) {
        return "notes must contain 1..32 notes";
    }

    int total_ms = 0;
    for (int i = 0; i < n; i++) {
        const cJSON *note = cJSON_GetArrayItem(json, i);
        int freq, ms;
        if (!cJSON_IsArray(note) || cJSON_GetArraySize(note) != 2 ||
            !http_json_to_int(cJSON_GetArrayItem(note, 0), 0, BUZZER_FREQ_MAX_HZ, &freq) ||
            !http_json_to_int(cJSON_GetArrayItem(note, 1), BUZZER_NOTE_MIN_MS, BUZZER_NOTE_MAX_MS, &ms)) {
            return "each note must be [freq_hz 0 or 50..10000, duration_ms 10..5000]";
        }
        if (freq != 0 && freq < BUZZER_FREQ_MIN_HZ) {
            return "each note must be [freq_hz 0 or 50..10000, duration_ms 10..5000]";
        }
        notes[i] = (buzzer_note_t){ .freq_hz = freq, .duration_ms = ms };
        total_ms += ms;
    }
    if (total_ms > BUZZER_TOTAL_MAX_MS) {
        return "melody longer than 10 s";
    }
    *count = n;
    return NULL;
}

static esp_err_t handle_play(httpd_req_t *req)
{
    if (!buzzer_ready()) {
        return http_send_error(req, HTTPD_503, "buzzer unavailable");
    }

    cJSON *body;
    if (http_read_json(req, &body) != ESP_OK) {
        return ESP_OK; /* error response already sent */
    }
    buzzer_note_t notes[BUZZER_MAX_NOTES];
    size_t count = 0;
    const char *error = parse_notes(cJSON_GetObjectItemCaseSensitive(body, "notes"), notes, &count);
    cJSON_Delete(body);

    if (error) {
        ESP_LOGW(TAG, "Rejected: %s", error);
        return http_send_error(req, HTTPD_400, error);
    }
    if (buzzer_play(notes, count) != ESP_OK) {
        return http_send_error(req, HTTPD_500, "buzzer command failed");
    }
    return send_state(req);
}

static esp_err_t handle_stop(httpd_req_t *req)
{
    if (!buzzer_ready()) {
        return http_send_error(req, HTTPD_503, "buzzer unavailable");
    }
    if (buzzer_stop() != ESP_OK) {
        return http_send_error(req, HTTPD_500, "stop failed");
    }
    return send_state(req);
}

esp_err_t api_buzzer_register(httpd_handle_t server)
{
    static const httpd_uri_t routes[] = {
        { .uri = "/api/buzzer", .method = HTTP_POST, .handler = handle_play },
        { .uri = "/api/buzzer/stop", .method = HTTP_POST, .handler = handle_stop },
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
        esp_err_t err = httpd_register_uri_handler(server, &routes[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
