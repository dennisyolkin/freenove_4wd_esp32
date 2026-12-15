#include "hardware/adc1.h"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "adc1";

/*
 * 12 dB attenuation lets the ADC measure up to ~3.1 V at the pin. Lower attenuations are more
 * precise but top out at 1..1.75 V, too low for the light sensor's 0..3.3 V.
 */
#define ADC_ATTEN           ADC_ATTEN_DB_12
#define ADC_BITWIDTH        ADC_BITWIDTH_12     /* raw values 0..4095 */
#define UNCALIBRATED_FULL_MV 3100               /* rough full scale at 12 dB without calibration */
#define DEFAULT_VREF_MV     1100                /* only used if the chip has no factory calibration */

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;    /* NULL if calibration is unavailable */

esp_err_t adc1_init(void)
{
    ESP_RETURN_ON_FALSE(!s_adc, ESP_ERR_INVALID_STATE, TAG, "already initialised");

    const adc_oneshot_unit_init_cfg_t unit_config = { .unit_id = ADC_UNIT_1 };
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_config, &s_adc), TAG, "ADC unit");

    /* Raw ADC values differ per chip; the factory values in eFuse correct that (line fitting on ESP32). */
    const adc_cali_line_fitting_config_t cali_config = {
        .unit_id = ADC_UNIT_1,
        .atten = ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH,
        .default_vref = DEFAULT_VREF_MV,
    };
    if (adc_cali_create_scheme_line_fitting(&cali_config, &s_cali) != ESP_OK) {
        s_cali = NULL;
        ESP_LOGW(TAG, "No ADC calibration: readings will be less accurate");
    }
    return ESP_OK;
}

bool adc1_ready(void)
{
    return s_adc != NULL;
}

esp_err_t adc1_add_gpio(int gpio, adc_channel_t *channel)
{
    ESP_RETURN_ON_FALSE(adc1_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");

    /* The driver knows which ADC unit and channel a GPIO belongs to. */
    adc_unit_t unit;
    ESP_RETURN_ON_ERROR(adc_oneshot_io_to_channel(gpio, &unit, channel), TAG, "GPIO%d is not an ADC pin", gpio);
    ESP_RETURN_ON_FALSE(unit == ADC_UNIT_1, ESP_ERR_INVALID_ARG, TAG, "GPIO%d is not on ADC1", gpio);

    const adc_oneshot_chan_cfg_t channel_config = { .atten = ADC_ATTEN, .bitwidth = ADC_BITWIDTH };
    ESP_RETURN_ON_ERROR(adc_oneshot_config_channel(s_adc, *channel, &channel_config), TAG, "channel");
    return ESP_OK;
}

esp_err_t adc1_read_mv(adc_channel_t channel, int samples, int *mv)
{
    ESP_RETURN_ON_FALSE(adc1_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_FALSE(samples > 0 && mv, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    int sum = 0;
    for (int i = 0; i < samples; i++) {
        int raw;
        ESP_RETURN_ON_ERROR(adc_oneshot_read(s_adc, channel, &raw), TAG, "read");
        sum += raw;
    }
    int raw_avg = sum / samples;

    if (s_cali) {
        ESP_RETURN_ON_ERROR(adc_cali_raw_to_voltage(s_cali, raw_avg, mv), TAG, "calibrate");
    } else {
        *mv = raw_avg * UNCALIBRATED_FULL_MV / 4095;
    }
    return ESP_OK;
}
