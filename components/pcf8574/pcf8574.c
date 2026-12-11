#include "pcf8574.h"

#include <stdlib.h>

#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "pcf8574";

#define I2C_TIMEOUT_MS 50

struct pcf8574 {
    i2c_master_dev_handle_t i2c;
};

esp_err_t pcf8574_create(i2c_master_bus_handle_t bus, const pcf8574_config_t *config,
                         pcf8574_handle_t *out)
{
    ESP_RETURN_ON_FALSE(bus && config && out, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    pcf8574_handle_t dev = calloc(1, sizeof(*dev));
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_NO_MEM, TAG, "no memory");

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = config->address,
        .scl_speed_hz = config->scl_speed_hz,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &dev_config, &dev->i2c);
    if (err == ESP_OK) {
        /* Don't rely on the power-up state: the pins may have been changed before an ESP32 reset. */
        err = pcf8574_write(dev, config->initial_output);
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

esp_err_t pcf8574_read(pcf8574_handle_t dev, uint8_t *value)
{
    ESP_RETURN_ON_FALSE(dev && value, ESP_ERR_INVALID_ARG, TAG, "invalid argument");
    return i2c_master_receive(dev->i2c, value, 1, I2C_TIMEOUT_MS);
}

esp_err_t pcf8574_write(pcf8574_handle_t dev, uint8_t value)
{
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_INVALID_ARG, TAG, "dev is NULL");
    return i2c_master_transmit(dev->i2c, &value, 1, I2C_TIMEOUT_MS);
}
