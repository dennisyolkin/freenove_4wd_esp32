#include "hardware/light_sensor.h"

#include "esp_check.h"
#include "esp_log.h"

#include "board.h"
#include "hardware/adc1.h"

static const char *TAG = "light_sensor";

/*
 * Averaging 16 samples (~1 ms) smooths ADC noise. Room lights flicker at 100/120 Hz, which a 1 ms
 * window doesn't average out; the divider cancels most of it, since both sides flicker together.
 */
#define SAMPLES     16

static bool s_ready;
static adc_channel_t s_channel;

esp_err_t light_sensor_init(void)
{
    ESP_RETURN_ON_FALSE(!s_ready, ESP_ERR_INVALID_STATE, TAG, "already initialised");
    ESP_RETURN_ON_ERROR(adc1_add_gpio(BOARD_LIGHT_GPIO, &s_channel), TAG, "ADC channel");
    s_ready = true;

    light_reading_t reading;
    if (light_sensor_read(&reading) == ESP_OK) {
        ESP_LOGI(TAG, "Ready on GPIO%d: %d mV, balance %d", BOARD_LIGHT_GPIO, reading.voltage_mv, reading.balance);
    }
    return ESP_OK;
}

bool light_sensor_ready(void)
{
    return s_ready;
}

esp_err_t light_sensor_read(light_reading_t *out)
{
    ESP_RETURN_ON_FALSE(s_ready, ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_ERROR(adc1_read_mv(s_channel, SAMPLES, &out->voltage_mv), TAG, "read");

    /*
     * Light on one side lowers that photoresistor's resistance. The left one is between the pin
     * and GND, so light on the left pulls the voltage down: below half the supply = left.
     */
    const int half_mv = BOARD_LIGHT_SUPPLY_MV / 2;
    int balance = (out->voltage_mv - half_mv) * 100 / half_mv;
    out->balance = balance < -100 ? -100 : (balance > 100 ? 100 : balance);
    return ESP_OK;
}
