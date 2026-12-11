#pragma once

#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

/*
 * Driver for the PCF8574: 8-bit I/O expander on I2C. It has no registers:
 * reading one byte returns the level of all 8 pins, writing one byte sets them.
 *
 * Pins are "quasi-bidirectional": a pin written as 1 is only weakly pulled high, so an
 * external signal can pull it low (= use it as an input); a pin written as 0 is driven low.
 */

typedef struct pcf8574 *pcf8574_handle_t;

typedef struct {
    uint8_t address;        /* 7-bit I2C address */
    uint32_t scl_speed_hz;  /* I2C clock for this device, up to 100 kHz */
    uint8_t initial_output; /* written at create(); 0xFF = all pins usable as inputs */
} pcf8574_config_t;

/** Add the chip on `bus` and write `initial_output` to its pins. */
esp_err_t pcf8574_create(i2c_master_bus_handle_t bus, const pcf8574_config_t *config,
                         pcf8574_handle_t *out);

/** Read the current level of all 8 pins (bit n = pin Pn). */
esp_err_t pcf8574_read(pcf8574_handle_t dev, uint8_t *value);

/** Set the pins: 1 = weak high / input, 0 = driven low. */
esp_err_t pcf8574_write(pcf8574_handle_t dev, uint8_t value);
