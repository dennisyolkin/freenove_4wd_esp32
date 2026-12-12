#pragma once

#include <stdint.h>

#include "esp_err.h"

/*
 * Driver for the HC-SR04 ultrasonic distance sensor.
 *
 * The module does all the acoustics itself: a >= 10 us pulse on Trig starts a measurement, and it
 * then holds Echo high for exactly the time the sound takes to reach an object and come back.
 * This driver times the Echo pulse with the ESP32's MCPWM capture unit, which timestamps both
 * edges in hardware; the calling task sleeps meanwhile. Safe to call from several tasks.
 */

typedef struct hcsr04 *hcsr04_handle_t;

typedef struct {
    int trig_gpio;
    int echo_gpio;
    uint32_t timeout_ms;    /* give up if Echo hasn't ended by then (no echo / sensor missing) */
} hcsr04_config_t;

/** Set up the Trig output, the capture unit on Echo and its interrupt. */
esp_err_t hcsr04_create(const hcsr04_config_t *config, hcsr04_handle_t *out);

/**
 * Trigger one measurement and wait for it. `*echo_us` is the Echo pulse length (the sound's
 * round-trip time). ESP_ERR_TIMEOUT if no complete pulse arrived within the timeout.
 */
esp_err_t hcsr04_measure(hcsr04_handle_t dev, uint32_t *echo_us);
