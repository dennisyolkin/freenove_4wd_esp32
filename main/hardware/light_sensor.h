#pragma once

#include <stdbool.h>

#include "esp_err.h"

/*
 * The two photoresistors on the car's head, wired as a voltage divider into one ADC pin.
 * The output depends only on the ratio of the two resistances, so it tells which side gets
 * more light, not how bright the room is.
 */

typedef struct {
    int voltage_mv;     /* divider midpoint at the pin; ~half the supply when both sides are equal */
    int balance;        /* -100..100: 0 = even, negative = brighter on the left, positive = right */
} light_reading_t;

/** Set up the ADC channel (adc1_init() must have been called). */
esp_err_t light_sensor_init(void);

/** False if light_sensor_init() was not called or failed. */
bool light_sensor_ready(void);

/** Measure now (averages several samples, about 1 ms). */
esp_err_t light_sensor_read(light_reading_t *out);
