#include "ht16k33.h"

#include <stdlib.h>

#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "ht16k33";

/* ---- Commands: one byte each; the low bits carry the parameter ---- */
#define CMD_RAM             0x00    /* followed by display data, address auto-increments */
#define CMD_SYSTEM_SETUP    0x20
#define   SYSTEM_OSC_ON     0x01    /* the chip powers up with its oscillator off (standby) */
#define CMD_DISPLAY_SETUP   0x80
#define   DISPLAY_ON        0x01
#define   BLINK_OFF         0x00    /* bits 2..1: 0 = off, 1 = 2 Hz, 2 = 1 Hz, 3 = 0.5 Hz */
#define CMD_DIMMING         0xE0    /* | 0..15 */

#define I2C_TIMEOUT_MS      50

struct ht16k33 {
    i2c_master_dev_handle_t i2c;
};

static esp_err_t send_cmd(ht16k33_handle_t dev, uint8_t cmd)
{
    return i2c_master_transmit(dev->i2c, &cmd, 1, I2C_TIMEOUT_MS);
}

static esp_err_t setup_chip(ht16k33_handle_t dev, uint8_t brightness)
{
    static const uint8_t blank[HT16K33_RAM_SIZE] = { 0 };
    ESP_RETURN_ON_ERROR(send_cmd(dev, CMD_SYSTEM_SETUP | SYSTEM_OSC_ON), TAG, "oscillator on");
    /* Clear before switching on, so an old picture never flashes up. */
    ESP_RETURN_ON_ERROR(ht16k33_write(dev, blank), TAG, "clear");
    ESP_RETURN_ON_ERROR(ht16k33_set_brightness(dev, brightness), TAG, "brightness");
    ESP_RETURN_ON_ERROR(send_cmd(dev, CMD_DISPLAY_SETUP | DISPLAY_ON | BLINK_OFF), TAG, "display on");
    return ESP_OK;
}

esp_err_t ht16k33_create(i2c_master_bus_handle_t bus, const ht16k33_config_t *config,
                         ht16k33_handle_t *out)
{
    ESP_RETURN_ON_FALSE(bus && config && out, ESP_ERR_INVALID_ARG, TAG, "invalid argument");
    ESP_RETURN_ON_FALSE(config->brightness <= HT16K33_BRIGHTNESS_MAX, ESP_ERR_INVALID_ARG, TAG,
                        "brightness out of range");

    ht16k33_handle_t dev = calloc(1, sizeof(*dev));
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_NO_MEM, TAG, "no memory");

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = config->address,
        .scl_speed_hz = config->scl_speed_hz,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &dev_config, &dev->i2c);
    if (err == ESP_OK) {
        err = setup_chip(dev, config->brightness);
        if (err != ESP_OK) {
            i2c_master_bus_rm_device(dev->i2c);
        }
    }
    if (err != ESP_OK) {
        free(dev);
        ESP_LOGE(TAG, "init at 0x%02X failed: %s", config->address, esp_err_to_name(err));
        return err;
    }

    *out = dev;
    return ESP_OK;
}

esp_err_t ht16k33_set_brightness(ht16k33_handle_t dev, uint8_t level)
{
    ESP_RETURN_ON_FALSE(dev && level <= HT16K33_BRIGHTNESS_MAX, ESP_ERR_INVALID_ARG, TAG, "invalid argument");
    return send_cmd(dev, CMD_DIMMING | level);
}

esp_err_t ht16k33_write(ht16k33_handle_t dev, const uint8_t ram[HT16K33_RAM_SIZE])
{
    ESP_RETURN_ON_FALSE(dev && ram, ESP_ERR_INVALID_ARG, TAG, "invalid argument");
    uint8_t buf[1 + HT16K33_RAM_SIZE];
    buf[0] = CMD_RAM;
    for (int i = 0; i < HT16K33_RAM_SIZE; i++) {
        buf[1 + i] = ram[i];
    }
    return i2c_master_transmit(dev->i2c, buf, sizeof(buf), I2C_TIMEOUT_MS);
}
