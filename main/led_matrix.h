#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

/*
 * The 16 x 8 LED matrix ("eyes") on the front of the car.
 *
 * A picture is 8 rows, top to bottom; each row is a uint16_t where bit x is column x
 * (bit 0 = leftmost LED, as seen from in front of the car).
 */

#define LED_MATRIX_WIDTH            16
#define LED_MATRIX_HEIGHT           8
#define LED_MATRIX_BRIGHTNESS_MAX   15

/** Set up the matrix on `bus`: blank, default brightness. */
esp_err_t led_matrix_init(i2c_master_bus_handle_t bus);

/** False if led_matrix_init() was not called or failed (e.g. matrix missing). */
bool led_matrix_ready(void);

/** Show a picture. */
esp_err_t led_matrix_show(const uint16_t rows[LED_MATRIX_HEIGHT]);

/** Set the brightness, 0..15. */
esp_err_t led_matrix_set_brightness(int level);

/** The picture currently shown and the brightness. */
void led_matrix_get(uint16_t rows[LED_MATRIX_HEIGHT], int *brightness);
