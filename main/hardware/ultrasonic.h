#pragma once

#include <stdbool.h>

#include "esp_err.h"

/*
 * Distance to the object in front of the ultrasonic sensor.
 * Reliable range is about 20..2000 mm; soft or steeply angled surfaces may give no echo.
 */

/** Set up the sensor. */
esp_err_t ultrasonic_init(void);

/** False if ultrasonic_init() was not called or failed. */
bool ultrasonic_ready(void);

/**
 * Measure once. `*found` is false when no echo came back (nothing in range);
 * `*distance_mm` is only valid when `*found` is true.
 */
esp_err_t ultrasonic_measure_mm(int *distance_mm, bool *found);

/** Median of `count` measurements (1..5): ignores occasional bad readings. */
esp_err_t ultrasonic_measure_median_mm(int count, int *distance_mm, bool *found);
