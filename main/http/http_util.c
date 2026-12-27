#include "http/http_util.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "esp_log.h"
#include "lwip/sockets.h" /* inet_pton() */
#include "sdkconfig.h"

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

/* Request bodies are small JSON commands; anything bigger is rejected. */
#define MAX_JSON_BODY 1024
/* Each receive timeout is the server's recv_wait_timeout (5 s by default). */
#define MAX_RECV_TIMEOUTS 2

esp_err_t http_read_json(httpd_req_t *req, cJSON **out)
{
    *out = NULL;
    if (req->content_len == 0) {
        http_send_error(req, HTTPD_400, "request body must be a JSON object");
        return ESP_FAIL;
    }
    if (req->content_len > MAX_JSON_BODY) {
        http_send_error(req, "413 Content Too Large", "request body too large");
        return ESP_FAIL;
    }

    /*
     * The body may arrive in several TCP segments: keep reading until we have content_len bytes.
     * Heap, not stack: the HTTP server task has a small stack (4 KB by default).
     */
    char *body = malloc(req->content_len + 1);
    if (!body) {
        http_send_error(req, HTTPD_500, "out of memory");
        return ESP_FAIL;
    }
    size_t received = 0;
    int timeouts = 0;
    while (received < req->content_len) {
        int n = httpd_req_recv(req, body + received, req->content_len - received);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts <= MAX_RECV_TIMEOUTS) {
            continue; /* slow client: wait a little longer */
        }
        if (n <= 0) {
            free(body);
            return ESP_FAIL; /* connection closed: nobody to answer */
        }
        received += n;
    }
    body[received] = '\0';

    cJSON *json = cJSON_Parse(body);
    free(body);
    if (!cJSON_IsObject(json)) {
        cJSON_Delete(json); /* NULL-safe */
        http_send_error(req, HTTPD_400, "request body must be a JSON object");
        return ESP_FAIL;
    }
    *out = json;
    return ESP_OK;
}

bool http_json_to_int(const cJSON *item, int min, int max, int *value)
{
    /*
     * JSON numbers are doubles: require a whole number in range. The range check comes
     * before the (int) cast, because casting an out-of-range double is undefined in C.
     */
    if (!cJSON_IsNumber(item)) {
        return false;
    }
    double v = cJSON_GetNumberValue(item);
    if (v < min || v > max || v != (double)(int)v) {
        return false;
    }
    *value = (int)v;
    return true;
}

bool http_json_int(const cJSON *obj, const char *name, int min, int max, int *value, bool *valid)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, name);
    if (!item) {
        return false;
    }
    if (!http_json_to_int(item, min, max, value)) {
        *valid = false;
    }
    return true;
}

bool http_is_same_origin(httpd_req_t *req)
{
    if (httpd_req_get_hdr_value_len(req, "Origin") == 0) {
        return true;
    }
    char origin[80]; /* "http://minicar.local"; longer ones can't be ours */
    char host[80];
    if (httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof(origin)) != ESP_OK ||
        httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) != ESP_OK) {
        return false;
    }
    const char *scheme_end = strstr(origin, "://");
    return scheme_end && strcasecmp(scheme_end + 3, host) == 0;
}

/* `host` is a Host header: a name or an IP address, maybe with a port. */
static bool is_own_host(const char *host)
{
    if (host[0] == '[') {
        return true; /* an IPv6 address: names can't contain brackets */
    }
    char name[64];
    const size_t len = strcspn(host, ":"); /* without the port */
    if (len >= sizeof(name)) {
        return false;
    }
    memcpy(name, host, len);
    name[len] = '\0';

    struct in_addr address;
    return strcasecmp(name, CONFIG_MINICAR_HOSTNAME ".local") == 0 ||
           strcasecmp(name, CONFIG_MINICAR_HOSTNAME) == 0 ||
           inet_pton(AF_INET, name, &address) == 1;
}

bool http_is_own_host(httpd_req_t *req)
{
    if (httpd_req_get_hdr_value_len(req, "Host") == 0) {
        return true;
    }
    char host[80];
    return httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) == ESP_OK && is_own_host(host);
}

typedef esp_err_t (*handler_t)(httpd_req_t *req);

static esp_err_t refuse_host(httpd_req_t *req)
{
    ESP_LOGW(TAG, "Refused %s: not addressed to this car", req->uri);
    return http_send_error(req, "403 Forbidden",
                           "use http://" CONFIG_MINICAR_HOSTNAME ".local or the car's IP address");
}

static esp_err_t run_get(httpd_req_t *req)
{
    if (!http_is_own_host(req)) {
        return refuse_host(req);
    }
    handler_t handler = (handler_t)req->user_ctx;
    return handler(req);
}

/*
 * Browsers send a POST to any address a website asks for, this car included; they only hide the
 * answer from the website. So the car itself must refuse other websites' commands.
 */
static esp_err_t run_command(httpd_req_t *req)
{
    if (!http_is_own_host(req)) {
        return refuse_host(req);
    }
    if (!http_is_same_origin(req)) {
        ESP_LOGW(TAG, "Refused %s from another website", req->uri);
        return http_send_error(req, "403 Forbidden", "only the car's own page may send commands");
    }
    handler_t handler = (handler_t)req->user_ctx;
    return handler(req);
}

static esp_err_t register_route(httpd_handle_t server, const char *uri, httpd_method_t method,
                                handler_t run, handler_t handler)
{
    const httpd_uri_t route = {
        .uri = uri,
        .method = method,
        .handler = run,
        .user_ctx = (void *)handler,
    };
    return httpd_register_uri_handler(server, &route); /* copies the route */
}

esp_err_t http_register_get(httpd_handle_t server, const char *uri, handler_t handler)
{
    return register_route(server, uri, HTTP_GET, run_get, handler);
}

esp_err_t http_register_command(httpd_handle_t server, const char *uri, handler_t handler)
{
    return register_route(server, uri, HTTP_POST, run_command, handler);
}
