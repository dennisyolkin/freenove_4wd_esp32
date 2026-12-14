#include "api/api_ir.h"

#include "cJSON.h"

#include "hardware/ir_remote.h"
#include "http/http_util.h"

#define HTTPD_503 "503 Service Unavailable"

static esp_err_t handle_get(httpd_req_t *req)
{
    if (!ir_remote_ready()) {
        return http_send_error(req, HTTPD_503, "IR receiver unavailable");
    }

    ir_remote_key_t key;
    uint32_t presses;
    bool have = ir_remote_last(&key, &presses);

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    if (have) {
        cJSON *last = cJSON_AddObjectToObject(root, "last");
        cJSON_AddNumberToObject(last, "address", key.address);
        cJSON_AddNumberToObject(last, "command", key.command);
        if (key.key) {
            cJSON_AddStringToObject(last, "key", key.key);
        } else {
            cJSON_AddNullToObject(last, "key");
        }
        cJSON_AddNumberToObject(last, "repeats", key.repeats);
        cJSON_AddNumberToObject(last, "age_ms", key.age_ms);
    } else {
        cJSON_AddNullToObject(root, "last");
    }
    cJSON_AddNumberToObject(root, "presses", presses);

    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

esp_err_t api_ir_register(httpd_handle_t server)
{
    static const httpd_uri_t route = { .uri = "/api/ir", .method = HTTP_GET, .handler = handle_get };
    return httpd_register_uri_handler(server, &route);
}
