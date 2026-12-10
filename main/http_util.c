#include "http_util.h"

#include "esp_log.h"

static const char *TAG = "http_util";

static esp_err_t send_json_with_status(httpd_req_t *req, const char *status, const cJSON *json)
{
    /* cJSON_PrintUnformatted allocates the output string on the heap; we must free it. */
    char *body = cJSON_PrintUnformatted(json);
    if (!body) {
        ESP_LOGE(TAG, "Out of memory while serializing JSON for %s", req->uri);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, NULL);
    }

    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    /* API data is live: never let the browser serve a cached copy. */
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    esp_err_t err = httpd_resp_sendstr(req, body);
    cJSON_free(body);
    return err;
}

esp_err_t http_send_json(httpd_req_t *req, const cJSON *json)
{
    return send_json_with_status(req, HTTPD_200, json);
}

esp_err_t http_send_error(httpd_req_t *req, const char *status, const char *message)
{
    cJSON *json = cJSON_CreateObject();
    if (!json) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, NULL);
    }
    cJSON_AddStringToObject(json, "error", message);

    esp_err_t err = send_json_with_status(req, status, json);
    cJSON_Delete(json);
    return err;
}
