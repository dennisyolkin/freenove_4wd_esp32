#include "hardware/led_matrix.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "ht16k33.h"

#include "board.h"

static const char *TAG = "led_matrix";

static ht16k33_handle_t s_chip;
static SemaphoreHandle_t s_lock;                /* guards the framebuffer, brightness and chip writes */
static uint16_t s_rows[LED_MATRIX_HEIGHT];      /* framebuffer: the picture currently shown */
static int s_brightness;

/*
 * Convert our picture into the chip's display memory, applying the mounting flags.
 * Chip layout: COM line n uses bytes 2n (ROW0..7) and 2n+1 (ROW8..15).
 * On this module COM n is column n of each matrix, and ROW0..7 / ROW8..15 are the rows of
 * the left / right matrix: so byte 2*col + half, bit row.
 */
static void picture_to_ram(const uint16_t rows[LED_MATRIX_HEIGHT], uint8_t ram[HT16K33_RAM_SIZE])
{
    memset(ram, 0, HT16K33_RAM_SIZE);
    for (int y = 0; y < LED_MATRIX_HEIGHT; y++) {
        int row = BOARD_MATRIX_FLIP_Y ? LED_MATRIX_HEIGHT - 1 - y : y;
        for (int x = 0; x < LED_MATRIX_WIDTH; x++) {
            if (!(rows[y] & (1u << x))) {
                continue;
            }
            int half = x / 8;       /* 0 = left matrix, 1 = right matrix */
            int col = x % 8;        /* column within that matrix */
            if (BOARD_MATRIX_MIRROR_X) {
                col = 7 - col;
            }
            if (BOARD_MATRIX_SWAP_HALVES) {
                half = 1 - half;
            }
            ram[2 * col + half] |= 1u << row;
        }
    }
}

esp_err_t led_matrix_init(i2c_master_bus_handle_t bus)
{
    ESP_RETURN_ON_FALSE(!s_chip, ESP_ERR_INVALID_STATE, TAG, "already initialised");

    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "no memory for mutex");

    const ht16k33_config_t config = {
        .address = BOARD_I2C_ADDR_VK16K33,
        .scl_speed_hz = BOARD_MATRIX_I2C_HZ,
        .brightness = BOARD_MATRIX_BRIGHTNESS,
    };
    ESP_RETURN_ON_ERROR(ht16k33_create(bus, &config, &s_chip), TAG, "VK16K33");
    s_brightness = BOARD_MATRIX_BRIGHTNESS;

    ESP_LOGI(TAG, "Ready (brightness %d/%d)", s_brightness, LED_MATRIX_BRIGHTNESS_MAX);
    return ESP_OK;
}

bool led_matrix_ready(void)
{
    return s_chip != NULL;
}

esp_err_t led_matrix_show(const uint16_t rows[LED_MATRIX_HEIGHT])
{
    ESP_RETURN_ON_FALSE(led_matrix_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    uint8_t ram[HT16K33_RAM_SIZE];
    picture_to_ram(rows, ram);

    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = ht16k33_write(s_chip, ram);
    if (err == ESP_OK) {
        memcpy(s_rows, rows, sizeof(s_rows));
    }
    xSemaphoreGive(s_lock);
    return err;
}

esp_err_t led_matrix_set_brightness(int level)
{
    ESP_RETURN_ON_FALSE(led_matrix_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_FALSE(level >= 0 && level <= LED_MATRIX_BRIGHTNESS_MAX, ESP_ERR_INVALID_ARG, TAG,
                        "brightness out of range");

    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = ht16k33_set_brightness(s_chip, (uint8_t)level);
    if (err == ESP_OK) {
        s_brightness = level;
    }
    xSemaphoreGive(s_lock);
    return err;
}

void led_matrix_get(uint16_t rows[LED_MATRIX_HEIGHT], int *brightness)
{
    memset(rows, 0, sizeof(uint16_t) * LED_MATRIX_HEIGHT);
    *brightness = 0;
    if (!led_matrix_ready()) {
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    memcpy(rows, s_rows, sizeof(s_rows));
    *brightness = s_brightness;
    xSemaphoreGive(s_lock);
}
