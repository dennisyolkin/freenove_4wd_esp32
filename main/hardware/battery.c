#include "hardware/battery.h"

#include "esp_check.h"
#include "esp_log.h"

#include "board.h"
#include "hardware/adc1.h"
#include "hardware/leds.h"

static const char *TAG = "battery";

#define SAMPLES             16      /* averaged per reading to reduce noise */

/*
 * Rough state of charge of one Li-ion cell at rest, by voltage. The curve is flat in the middle
 * and steep near empty, so a table with straight lines between points beats a single formula.
 */
typedef struct {
    int cell_mv;
    int percent;
} soc_point_t;

static const soc_point_t SOC_TABLE[] = {
    { 3300, 0 }, { 3500, 5 }, { 3650, 20 }, { 3750, 40 }, { 3850, 60 }, { 4000, 80 }, { 4200, 100 },
};
#define SOC_POINTS (sizeof(SOC_TABLE) / sizeof(SOC_TABLE[0]))

static bool s_ready;
static adc_channel_t s_channel;

static int percent_from_cell_mv(int cell_mv)
{
    if (cell_mv <= SOC_TABLE[0].cell_mv) {
        return 0;
    }
    for (size_t i = 1; i < SOC_POINTS; i++) {
        const soc_point_t *lo = &SOC_TABLE[i - 1], *hi = &SOC_TABLE[i];
        if (cell_mv <= hi->cell_mv) {
            /* Linear interpolation between the two neighbouring table points. */
            return lo->percent + (hi->percent - lo->percent) * (cell_mv - lo->cell_mv) /
                                     (hi->cell_mv - lo->cell_mv);
        }
    }
    return 100;
}

esp_err_t battery_init(void)
{
    ESP_RETURN_ON_FALSE(!s_ready, ESP_ERR_INVALID_STATE, TAG, "already initialised");
    ESP_RETURN_ON_ERROR(adc1_add_gpio(BOARD_BATTERY_GPIO, &s_channel), TAG, "ADC channel");
    s_ready = true;
    ESP_LOGI(TAG, "Ready on GPIO%d (ADC1 channel %d)", BOARD_BATTERY_GPIO, s_channel);

    battery_reading_t reading;
    if (battery_read(&reading) == ESP_OK) {
        if (reading.present) {
            ESP_LOGI(TAG, "%d mV (~%d %%)", reading.voltage_mv, reading.percent);
        } else {
            ESP_LOGW(TAG, "Not connected (%d mV): switched off or USB power only", reading.voltage_mv);
        }
    }
    return ESP_OK;
}

bool battery_ready(void)
{
    return s_ready;
}

esp_err_t battery_read(battery_reading_t *out)
{
    ESP_RETURN_ON_FALSE(battery_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");

    /* GPIO32 also drives the LEDs: borrow it so the divider, not the LED driver, sets the voltage. */
    int pin_mv;
    leds_borrow_pin();
    esp_err_t err = adc1_read_mv(s_channel, SAMPLES, &pin_mv);
    leds_return_pin();
    ESP_RETURN_ON_ERROR(err, TAG, "read");

    out->voltage_mv = pin_mv * BOARD_BATTERY_DIVIDER_X1000 / 1000;
    out->present = out->voltage_mv >= BOARD_BATTERY_PRESENT_MIN_MV;
    out->percent = out->present ? percent_from_cell_mv(out->voltage_mv / BOARD_BATTERY_CELLS) : 0;
    return ESP_OK;
}
