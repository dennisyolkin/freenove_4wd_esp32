#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "pca9685.h"

/*
 * The car's four DC motors, driven through the PCA9685.
 *
 * Speeds are percent, -100..100 (negative = reverse, 0 = coast). Non-zero speeds are
 * mapped above the motors' dead zone, so 1% already turns the wheel slowly.
 *
 * Safety: every command has a duration; when it expires the motors stop by themselves.
 * A lost network request therefore can't leave the car driving away.
 * An empty battery blocks the motors altogether, for every caller (see battery_monitor.h).
 */

typedef enum {
    MOTOR_M1,   /* front left */
    MOTOR_M2,   /* rear left */
    MOTOR_M3,   /* front right */
    MOTOR_M4,   /* rear right */
    MOTOR_COUNT
} motor_id_t;

#define MOTORS_SPEED_MAX            100
#define MOTORS_DURATION_DEFAULT_MS  1000
#define MOTORS_DURATION_MAX_MS      5000

/** Take control of the motors on `pwm` (shared PCA9685) and stop them. */
esp_err_t motors_init(pca9685_handle_t pwm);

/** False if motors_init() was not called or failed (e.g. PCA9685 missing). */
bool motors_ready(void);

/**
 * Block the motors, stopping them at once, or allow them again. While blocked, commands that would
 * move a wheel fail with ESP_ERR_NOT_ALLOWED; stopping still works.
 */
esp_err_t motors_set_blocked(bool blocked);

/** Drive the left (M1, M2) and right (M3, M4) sides for `duration_ms`, then stop. */
esp_err_t motors_set_sides(int left, int right, uint32_t duration_ms);

/**
 * Keep driving like this for another `duration_ms`, but only if the car still does. If it was stopped
 * or got another command meanwhile, nothing changes and the result is ESP_ERR_INVALID_STATE.
 */
esp_err_t motors_extend_sides(int left, int right, uint32_t duration_ms);

/** Drive a single wheel for `duration_ms`, all other wheels stopped. For diagnostics. */
esp_err_t motors_set_wheel(motor_id_t wheel, int speed, uint32_t duration_ms);

/** Stop all motors immediately (coast). */
esp_err_t motors_stop(void);

/** Current commanded speed of each wheel (percent). */
void motors_get_speeds(int speeds[MOTOR_COUNT]);
