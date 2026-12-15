#pragma once

#include <stdbool.h>

#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"

/*
 * The ESP32's ADC1 unit, shared by the analog inputs (battery, light sensor).
 * The driver allows one handle per unit, so this module owns it; devices add their channel.
 * ADC2 is not used: the Wi-Fi radio needs it.
 * All channels use 12 dB attenuation (0..~3.1 V at the pin) and the chip's factory calibration.
 */

/** Create the ADC1 unit and its calibration. */
esp_err_t adc1_init(void);

/** False if adc1_init() was not called or failed. */
bool adc1_ready(void);

/** Configure the ADC1 channel of `gpio`. Fails if the pin is not an ADC1 pin. */
esp_err_t adc1_add_gpio(int gpio, adc_channel_t *channel);

/** Average `samples` conversions of `channel` and convert to millivolts at the pin. Thread-safe. */
esp_err_t adc1_read_mv(adc_channel_t channel, int samples, int *mv);
