#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

/*
 * The car's shared I2C bus (GPIO 13/14). Created once; chip drivers receive the
 * bus handle and add their own device on it. Also knows which chips the board
 * should have, so it can check them at boot and for the /api/i2c endpoint.
 */

/** A chip the board is expected to have on the bus. */
typedef struct {
    uint8_t address;    /* 7-bit address */
    const char *chip;   /* e.g. "PCA9685" */
    const char *role;   /* what it drives on the car */
    bool optional;      /* may be unplugged: its absence is normal, not a fault */
} i2c_bus_known_device_t;

/** Maximum number of responding addresses recorded by a scan. */
#define I2C_BUS_SCAN_MAX 16

typedef struct {
    uint8_t addresses[I2C_BUS_SCAN_MAX]; /* responding addresses, ascending */
    size_t count;
} i2c_bus_scan_result_t;

/** Create the bus. Must be called once, before any other function here. */
esp_err_t i2c_bus_init(void);

/** Bus handle for chip drivers (NULL before i2c_bus_init()). */
i2c_master_bus_handle_t i2c_bus_handle(void);

/** The chips this board should have. Returns the number of entries in `*devices`. */
size_t i2c_bus_known_devices(const i2c_bus_known_device_t **devices);

/** Probe every valid 7-bit address (0x08..0x77) and record those that answer (ACK). */
esp_err_t i2c_bus_scan(i2c_bus_scan_result_t *result);

/** True if a chip answers at `address` right now. */
bool i2c_bus_probe(uint8_t address);

/** True if `address` is present in a scan result. */
bool i2c_bus_scan_contains(const i2c_bus_scan_result_t *result, uint8_t address);

/**
 * Scan and log each known chip as found/missing, plus any unexpected addresses.
 * Returns ESP_ERR_NOT_FOUND if a known chip that isn't optional did not answer.
 */
esp_err_t i2c_bus_check(void);
