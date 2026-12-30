/*
 * Freenove 4WD Car (ESP32) firmware — entry point.
 *
 * main.c only initialises shared system services and wires modules together;
 * the actual functionality lives in its own modules (net/, http/, hardware/, control/, system/, api/).
 */

#include <stdbool.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "pca9685.h"

#include "board.h"
#include "control/remote_control.h"
#include "hardware/adc1.h"
#include "hardware/battery.h"
#include "hardware/battery_monitor.h"
#include "hardware/buzzer.h"
#include "hardware/camera.h"
#include "hardware/distance_monitor.h"
#include "hardware/i2c_bus.h"
#include "hardware/ir_remote.h"
#include "hardware/led_matrix.h"
#include "hardware/leds.h"
#include "hardware/light_sensor.h"
#include "hardware/line_sensor.h"
#include "hardware/motors.h"
#include "hardware/servos.h"
#include "hardware/ultrasonic.h"
#include "http/http_server.h"
#include "net/discovery.h"
#include "net/wifi.h"
#include "system/firmware_update.h"

static const char *TAG = "main";

#define WIFI_CONNECT_TIMEOUT_MS 30000

/* NVS (non-volatile storage in flash) is used by the Wi-Fi driver to store calibration data. */
static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        /* Partition is full or was written by a newer format: wipe it and retry. */
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

/* One PCA9685 instance, shared by the motors and the servos. */
static void start_pwm_devices(void)
{
    const pca9685_config_t pwm_config = {
        .address = BOARD_I2C_ADDR_PCA9685,
        .scl_speed_hz = BOARD_PCA9685_I2C_HZ,
        .pwm_freq_hz = BOARD_PCA9685_PWM_HZ,
    };
    pca9685_handle_t pwm;
    if (pca9685_create(i2c_bus_handle(), &pwm_config, &pwm) != ESP_OK) {
        ESP_LOGE(TAG, "PCA9685 unavailable: motors and servos disabled");
        return;
    }
    if (motors_init(pwm) != ESP_OK) {
        ESP_LOGE(TAG, "Motors could not be initialised");
    }
    if (servos_init(pwm) != ESP_OK) {
        ESP_LOGE(TAG, "Servos could not be initialised");
    }
}

/* Car hardware on the I2C bus. Failures are logged, not fatal: the car stays reachable for diagnostics. */
static void start_hardware(void)
{
    /* GPIO devices first: they work even if the I2C bus is blocked. */
    if (buzzer_init() != ESP_OK) {
        ESP_LOGE(TAG, "Buzzer unavailable");
    }
    if (adc1_init() != ESP_OK) {
        ESP_LOGE(TAG, "ADC1 unavailable");
    }
    if (battery_init() != ESP_OK) {
        ESP_LOGE(TAG, "Battery monitor unavailable");
    }
    if (light_sensor_init() != ESP_OK) {
        ESP_LOGE(TAG, "Light sensor unavailable");
    }
    if (leds_init() != ESP_OK) { /* after battery_init(): they share GPIO32 */
        ESP_LOGE(TAG, "LEDs unavailable");
    }
    if (ultrasonic_init() != ESP_OK) {
        ESP_LOGE(TAG, "Ultrasonic sensor unavailable");
    } else if (distance_monitor_start() != ESP_OK) {
        ESP_LOGE(TAG, "Distance monitor unavailable");
    }
    if (ir_remote_init() != ESP_OK) {
        ESP_LOGE(TAG, "IR receiver unavailable");
    }

    if (i2c_bus_init() != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus could not be created");
        return;
    }
    i2c_bus_check(); /* logs found/missing chips */

    start_pwm_devices();
    if (line_sensor_init(i2c_bus_handle()) != ESP_OK) {
        ESP_LOGE(TAG, "Line sensor unavailable");
    }
    /* The matrix is optional and usually unplugged; only a connected one that fails is an error. */
    if (i2c_bus_probe(BOARD_I2C_ADDR_VK16K33) && led_matrix_init(i2c_bus_handle()) != ESP_OK) {
        ESP_LOGE(TAG, "LED matrix unavailable");
    }
}

static void start_networking(void)
{
    ESP_ERROR_CHECK(esp_netif_init());                /* TCP/IP stack */
    ESP_ERROR_CHECK(esp_event_loop_create_default()); /* default event loop for system events */

    if (wifi_start() != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi could not be started, networking disabled");
        return;
    }

    bool mdns_ok = discovery_start(CONFIG_MINICAR_HOSTNAME) == ESP_OK;
    if (!mdns_ok) {
        ESP_LOGW(TAG, "mDNS unavailable, use the IP address instead");
    }

    /* The server listens on all interfaces, so it can start before Wi-Fi is connected
     * and keeps working across reconnects. */
    if (http_server_start() != ESP_OK) {
        ESP_LOGE(TAG, "HTTP server could not be started");
    } else if (mdns_ok) {
        discovery_advertise_http(HTTP_SERVER_PORT);
    }

    if (wifi_wait_connected(WIFI_CONNECT_TIMEOUT_MS) != ESP_OK) {
        ESP_LOGW(TAG, "Not connected after %d s, still trying in the background",
                 WIFI_CONNECT_TIMEOUT_MS / 1000);
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting %s", CONFIG_MINICAR_HOSTNAME);

    ESP_ERROR_CHECK(firmware_update_init()); /* first: a new version may crash in the next lines */
    init_nvs();
    start_hardware();
    /*
     * After the motors: looking for the camera takes 0.8 s, and after a crash the wheels keep turning
     * until the motors are initialised. Not in start_hardware(), which gives up early if the I2C bus
     * fails; the camera has its own (SCCB on I2C port 1).
     */
    if (camera_init() != ESP_OK) {
        ESP_LOGE(TAG, "Camera unavailable");
    }
    /* Not in start_hardware() for the same reason. */
    if (battery_monitor_start() != ESP_OK) {
        ESP_LOGE(TAG, "Battery protection unavailable");
    }
    remote_control_start(); /* before the network: the remote works without it */
    start_networking();
}
