#include "hardware/leds.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "ws2812.h"

static const char *TAG = "leds";

static ws2812_handle_t s_strip;
static SemaphoreHandle_t s_lock;            /* guards everything below and the data pin */
static leds_rgb_t s_colors[LEDS_COUNT];     /* as set by the caller */
static int s_brightness = BOARD_LEDS_BRIGHTNESS;

/* Scale by brightness and send. Caller holds s_lock. */
static esp_err_t send_locked(void)
{
    uint8_t rgb[LEDS_COUNT][3];
    for (int i = 0; i < LEDS_COUNT; i++) {
        rgb[i][0] = s_colors[i].r * s_brightness / 255;
        rgb[i][1] = s_colors[i].g * s_brightness / 255;
        rgb[i][2] = s_colors[i].b * s_brightness / 255;
    }
    return ws2812_write(s_strip, rgb);
}

esp_err_t leds_init(void)
{
    ESP_RETURN_ON_FALSE(!s_strip, ESP_ERR_INVALID_STATE, TAG, "already initialised");
    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "no memory for mutex");

    const ws2812_config_t config = { .gpio = BOARD_LEDS_GPIO, .led_count = LEDS_COUNT };
    ESP_RETURN_ON_ERROR(ws2812_create(&config, &s_strip), TAG, "WS2812");
    ESP_RETURN_ON_ERROR(send_locked(), TAG, "switch off"); /* they may still show the last colours */
    ESP_LOGI(TAG, "Ready: %d LEDs on GPIO%d", LEDS_COUNT, BOARD_LEDS_GPIO);
    return ESP_OK;
}

bool leds_ready(void)
{
    return s_strip != NULL;
}

esp_err_t leds_set(const leds_rgb_t colors[LEDS_COUNT], int brightness)
{
    ESP_RETURN_ON_FALSE(leds_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_FALSE(brightness <= BOARD_LEDS_BRIGHTNESS_MAX, ESP_ERR_INVALID_ARG, TAG, "brightness");

    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (colors) {
        memcpy(s_colors, colors, sizeof(s_colors));
    }
    if (brightness >= 0) {
        s_brightness = brightness;
    }
    esp_err_t err = send_locked();
    xSemaphoreGive(s_lock);
    return err;
}

void leds_get(leds_rgb_t colors[LEDS_COUNT], int *brightness)
{
    if (!leds_ready()) {
        memset(colors, 0, sizeof(s_colors));
        *brightness = 0;
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    memcpy(colors, s_colors, sizeof(s_colors));
    *brightness = s_brightness;
    xSemaphoreGive(s_lock);
}

void leds_borrow_pin(void)
{
    if (!leds_ready()) {
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY); /* held until leds_return_pin() */
    if (ws2812_release_pin(s_strip) != ESP_OK) {
        ESP_LOGE(TAG, "Could not release the data pin");
    }
}

void leds_return_pin(void)
{
    if (!leds_ready()) {
        return;
    }
    /* Taking the pin back may glitch the line; re-sending puts the right colours back. */
    if (ws2812_restore_pin(s_strip) != ESP_OK || send_locked() != ESP_OK) {
        ESP_LOGE(TAG, "Could not take the data pin back");
    }
    xSemaphoreGive(s_lock);
}
