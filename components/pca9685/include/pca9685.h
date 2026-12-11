#pragma once

#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

/*
 * Driver for the NXP PCA9685: 16-channel, 12-bit PWM controller on I2C.
 *
 * Generic (knows nothing about motors or servos). All channels share one PWM
 * frequency; each channel's duty cycle is set in 1/4096 steps of the period.
 * Every function is a single I2C transaction, so the handle can be shared
 * between tasks (the I2C bus driver serialises transactions).
 */

#define PCA9685_CHANNEL_COUNT 16
#define PCA9685_DUTY_MAX      4096  /* duty value meaning "always on" */

typedef struct pca9685 *pca9685_handle_t;

typedef struct {
    uint8_t address;        /* 7-bit I2C address */
    uint32_t scl_speed_hz;  /* I2C clock for this device, up to 1 MHz */
    uint32_t pwm_freq_hz;   /* PWM frequency for all channels, 24..1526 Hz */
} pca9685_config_t;

/**
 * Add the chip on `bus` and bring it to a known state: all outputs off,
 * register auto-increment on, LED All Call address off, PWM frequency set.
 */
esp_err_t pca9685_create(i2c_master_bus_handle_t bus, const pca9685_config_t *config,
                         pca9685_handle_t *out);

/** Set one channel's duty cycle: 0 = always off, PCA9685_DUTY_MAX = always on. */
esp_err_t pca9685_set_duty(pca9685_handle_t dev, uint8_t channel, uint16_t duty);

/**
 * Set two neighbouring channels (`first_channel` and `first_channel + 1`) in one
 * I2C transaction. Both outputs change together at the I2C STOP condition.
 */
esp_err_t pca9685_set_duty_pair(pca9685_handle_t dev, uint8_t first_channel,
                                uint16_t duty_first, uint16_t duty_second);

/**
 * Set one channel to output a pulse of `pulse_us` microseconds at the start of every PWM period
 * (e.g. 500..2500 us for hobby servos at 50 Hz). Fails if the pulse is longer than the period.
 */
esp_err_t pca9685_set_pulse_us(pca9685_handle_t dev, uint8_t channel, uint32_t pulse_us);

/** Turn every channel off at once. */
esp_err_t pca9685_all_off(pca9685_handle_t dev);
