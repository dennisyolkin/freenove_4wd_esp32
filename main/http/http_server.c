#include "http/http_server.h"

#include "esp_check.h"
#include "esp_http_server.h"
#include "esp_log.h"

#include "api/api_buzzer.h"
#include "api/api_camera.h"
#include "api/api_crash.h"
#include "api/api_distance.h"
#include "api/api_drive.h"
#include "api/api_firmware.h"
#include "api/api_ir.h"
#include "api/api_leds.h"
#include "api/api_light.h"
#include "api/api_i2c.h"
#include "api/api_line.h"
#include "api/api_matrix.h"
#include "api/api_motors.h"
#include "api/api_servos.h"
#include "api/api_status.h"
#include "api/api_system.h"
#include "http/web_ui.h"

static const char *TAG = "http_server";

/* Route slots to reserve; registering more handlers than this fails. */
#define MAX_URI_HANDLERS 28

/* Checking the signature of a firmware update takes more than 3 KB of the default 4 KB. */
#define SERVER_STACK_SIZE 6144

static httpd_handle_t s_server;

static esp_err_t register_routes(httpd_handle_t server)
{
    ESP_RETURN_ON_ERROR(web_ui_register(server), TAG, "register /");
    ESP_RETURN_ON_ERROR(api_status_register(server), TAG, "register /api/status");
    ESP_RETURN_ON_ERROR(api_system_register(server), TAG, "register /api/system");
    ESP_RETURN_ON_ERROR(api_crash_register(server), TAG, "register /api/crash");
    ESP_RETURN_ON_ERROR(api_firmware_register(server), TAG, "register /api/firmware");
    ESP_RETURN_ON_ERROR(api_i2c_register(server), TAG, "register /api/i2c");
    ESP_RETURN_ON_ERROR(api_motors_register(server), TAG, "register /api/motors");
    ESP_RETURN_ON_ERROR(api_drive_register(server), TAG, "register /api/drive");
    ESP_RETURN_ON_ERROR(api_servos_register(server), TAG, "register /api/servos");
    ESP_RETURN_ON_ERROR(api_line_register(server), TAG, "register /api/line");
    ESP_RETURN_ON_ERROR(api_matrix_register(server), TAG, "register /api/matrix");
    ESP_RETURN_ON_ERROR(api_buzzer_register(server), TAG, "register /api/buzzer");
    ESP_RETURN_ON_ERROR(api_distance_register(server), TAG, "register /api/distance");
    ESP_RETURN_ON_ERROR(api_ir_register(server), TAG, "register /api/ir");
    ESP_RETURN_ON_ERROR(api_light_register(server), TAG, "register /api/light");
    ESP_RETURN_ON_ERROR(api_leds_register(server), TAG, "register /api/leds");
    ESP_RETURN_ON_ERROR(api_camera_register(server), TAG, "register /api/camera");
    return ESP_OK;
}

esp_err_t http_server_start(void)
{
    ESP_RETURN_ON_FALSE(!s_server, ESP_ERR_INVALID_STATE, TAG, "already started");

    /*
     * esp_http_server runs in its own FreeRTOS task and handles one request at a time.
     * Handlers therefore run in that task: they should be quick and must not block for long.
     */
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = HTTP_SERVER_PORT;
    config.max_uri_handlers = MAX_URI_HANDLERS;
    config.stack_size = SERVER_STACK_SIZE;
    /*
     * Only a handful of sockets are available (max_open_sockets = 7). Browsers keep idle
     * connections open, so let the server close the least-recently-used one when it runs out.
     */
    config.lru_purge_enable = true;

    ESP_RETURN_ON_ERROR(httpd_start(&s_server, &config), TAG, "httpd_start");
    ESP_RETURN_ON_ERROR(register_routes(s_server), TAG, "register routes");

    ESP_LOGI(TAG, "Listening on port %d", config.server_port);
    return ESP_OK;
}
