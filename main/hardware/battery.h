#pragma once

#include <stdbool.h>

#include "esp_err.h"

/*
 * Battery voltage, measured by the ESP32's ADC through the board's voltage divider.
 * The voltage sags while the motors draw current, so readings taken while driving are lower.
 */

typedef struct {
    bool present;       /* false: battery switched off or the car runs on USB only */
    int voltage_mv;     /* battery voltage in millivolts */
} battery_reading_t;

/** Set up the ADC channel (adc1_init() must have been called). */
esp_err_t battery_init(void);

/** False if battery_init() was not called or failed. */
bool battery_ready(void);

/** Rough state of charge 0..100 for a battery voltage, from a Li-ion voltage table. */
int battery_percent(int voltage_mv);

/** Measure now (averages several samples, about 1 ms). */
esp_err_t battery_read(battery_reading_t *out);
