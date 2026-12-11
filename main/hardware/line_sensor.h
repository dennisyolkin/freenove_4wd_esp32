#pragma once

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

/*
 * The 3-channel line-tracking sensor under the front of the car, read through the PCF8574.
 * Infrared sensors: avoid direct sunlight, which contains enough IR to blind them.
 */

typedef struct {
    bool left;      /* true = sees a dark line (or no surface at all) */
    bool middle;
    bool right;
} line_sensor_state_t;

/** Set up the PCF8574 on `bus`. */
esp_err_t line_sensor_init(i2c_master_bus_handle_t bus);

/** False if line_sensor_init() was not called or failed (e.g. PCF8574 missing). */
bool line_sensor_ready(void);

/** Read all three sensors (one I2C transaction). */
esp_err_t line_sensor_read(line_sensor_state_t *state);
