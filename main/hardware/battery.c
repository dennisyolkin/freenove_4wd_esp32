#include "hardware/battery.h"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_log.h"

#include "board.h"

static const char *TAG = "battery";

/*
 * 12 dB attenuation lets the ADC measure up to ~3.1 V at the pin; a full battery gives ~2.1 V
 * through the divider. Lower attenuations are more precise but top out at 1..1.75 V.
 */
#define ADC_ATTEN           ADC_ATTEN_DB_12
#define ADC_BITWIDTH        ADC_BITWIDTH_12     /* raw values 0..4095 */
#define SAMPLES             16                  /* averaged per reading to reduce noise */
#define DEFAULT_VREF_MV     1100                /* only used if the chip has no factory calibration */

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

static adc_oneshot_unit_handle_t s_adc;
static adc_channel_t s_channel;
static adc_cali_handle_t s_cali;    /* NULL if calibration is unavailable */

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
    ESP_RETURN_ON_FALSE(!s_adc, ESP_ERR_INVALID_STATE, TAG, "already initialised");

    /* The driver knows which ADC unit and channel a GPIO belongs to. */
    adc_unit_t unit;
    ESP_RETURN_ON_ERROR(adc_oneshot_io_to_channel(BOARD_BATTERY_GPIO, &unit, &s_channel), TAG,
                        "GPIO%d is not an ADC pin", BOARD_BATTERY_GPIO);
    /* ADC2 is used by the Wi-Fi radio; only ADC1 pins can be read while Wi-Fi is on. */
    ESP_RETURN_ON_FALSE(unit == ADC_UNIT_1, ESP_ERR_INVALID_ARG, TAG, "GPIO%d is not on ADC1",
                        BOARD_BATTERY_GPIO);

    const adc_oneshot_unit_init_cfg_t unit_config = { .unit_id = unit };
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_config, &s_adc), TAG, "ADC unit");

    const adc_oneshot_chan_cfg_t channel_config = { .atten = ADC_ATTEN, .bitwidth = ADC_BITWIDTH };
    esp_err_t err = adc_oneshot_config_channel(s_adc, s_channel, &channel_config);
    if (err != ESP_OK) {
        adc_oneshot_del_unit(s_adc);
        s_adc = NULL;
        ESP_LOGE(TAG, "ADC channel: %s", esp_err_to_name(err));
        return err;
    }

    /* Raw ADC values differ per chip; the factory values in eFuse correct that (line fitting on ESP32). */
    const adc_cali_line_fitting_config_t cali_config = {
        .unit_id = unit,
        .atten = ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH,
        .default_vref = DEFAULT_VREF_MV,
    };
    if (adc_cali_create_scheme_line_fitting(&cali_config, &s_cali) != ESP_OK) {
        s_cali = NULL;
        ESP_LOGW(TAG, "No ADC calibration: readings will be less accurate");
    }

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
    return s_adc != NULL;
}

esp_err_t battery_read(battery_reading_t *out)
{
    ESP_RETURN_ON_FALSE(battery_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");

    int sum = 0;
    for (int i = 0; i < SAMPLES; i++) {
        int raw;
        ESP_RETURN_ON_ERROR(adc_oneshot_read(s_adc, s_channel, &raw), TAG, "read");
        sum += raw;
    }
    int raw_avg = sum / SAMPLES;

    int pin_mv;
    if (s_cali) {
        ESP_RETURN_ON_ERROR(adc_cali_raw_to_voltage(s_cali, raw_avg, &pin_mv), TAG, "calibrate");
    } else {
        pin_mv = raw_avg * 3100 / 4095; /* rough: full scale is ~3.1 V at 12 dB */
    }

    out->voltage_mv = pin_mv * BOARD_BATTERY_DIVIDER_X1000 / 1000;
    out->present = out->voltage_mv >= BOARD_BATTERY_PRESENT_MIN_MV;
    out->percent = out->present ? percent_from_cell_mv(out->voltage_mv / BOARD_BATTERY_CELLS) : 0;
    return ESP_OK;
}
