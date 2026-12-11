#include "hardware/line_sensor.h"

#include "esp_check.h"
#include "esp_log.h"
#include "pcf8574.h"

#include "board.h"

static const char *TAG = "line_sensor";

static pcf8574_handle_t s_expander;

esp_err_t line_sensor_init(i2c_master_bus_handle_t bus)
{
    ESP_RETURN_ON_FALSE(!s_expander, ESP_ERR_INVALID_STATE, TAG, "already initialised");

    const pcf8574_config_t config = {
        .address = BOARD_I2C_ADDR_PCF8574,
        .scl_speed_hz = BOARD_PCF8574_I2C_HZ,
        .initial_output = 0xFF, /* all pins weak-high, so the sensors can pull them low */
    };
    ESP_RETURN_ON_ERROR(pcf8574_create(bus, &config, &s_expander), TAG, "PCF8574");

    line_sensor_state_t state;
    ESP_RETURN_ON_ERROR(line_sensor_read(&state), TAG, "first read");
    ESP_LOGI(TAG, "Ready (left=%d middle=%d right=%d)", state.left, state.middle, state.right);
    return ESP_OK;
}

bool line_sensor_ready(void)
{
    return s_expander != NULL;
}

esp_err_t line_sensor_read(line_sensor_state_t *state)
{
    ESP_RETURN_ON_FALSE(line_sensor_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    uint8_t pins;
    ESP_RETURN_ON_ERROR(pcf8574_read(s_expander, &pins), TAG, "read");

    /* No mutex needed: one I2C read, and the I2C driver serialises bus access. */
    state->left = pins & (1 << BOARD_LINE_LEFT_BIT);
    state->middle = pins & (1 << BOARD_LINE_MIDDLE_BIT);
    state->right = pins & (1 << BOARD_LINE_RIGHT_BIT);
    return ESP_OK;
}
