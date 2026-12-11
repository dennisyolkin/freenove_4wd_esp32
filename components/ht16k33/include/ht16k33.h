#pragma once

#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

/*
 * Driver for the Holtek HT16K33 LED matrix controller (and compatible clones such as the VK16K33).
 *
 * The chip multiplexes up to 8 "COM" lines x 16 "ROW" lines = 128 LEDs on its own: it lights one
 * COM line at a time, fast enough for the eye to see a steady picture. We only write its display
 * memory: 16 bytes, two per COM line (byte 2n = ROW0..7 of COM n, byte 2n+1 = ROW8..15).
 */

#define HT16K33_RAM_SIZE        16
#define HT16K33_BRIGHTNESS_MAX  15

typedef struct ht16k33 *ht16k33_handle_t;

typedef struct {
    uint8_t address;        /* 7-bit I2C address */
    uint32_t scl_speed_hz;  /* I2C clock for this device, up to 400 kHz */
    uint8_t brightness;     /* initial brightness, 0..15 */
} ht16k33_config_t;

/**
 * Add the chip on `bus`, start its oscillator, clear the display memory (it survives an ESP32
 * reset while the chip has power), set the brightness and switch the display on (no blink).
 */
esp_err_t ht16k33_create(i2c_master_bus_handle_t bus, const ht16k33_config_t *config,
                         ht16k33_handle_t *out);

/** Set the brightness: 0 (dimmest, still on) .. 15. */
esp_err_t ht16k33_set_brightness(ht16k33_handle_t dev, uint8_t level);

/** Write the whole display memory in one transaction. */
esp_err_t ht16k33_write(ht16k33_handle_t dev, const uint8_t ram[HT16K33_RAM_SIZE]);
