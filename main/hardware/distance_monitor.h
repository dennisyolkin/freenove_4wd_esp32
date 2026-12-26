#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * Measures the distance in the background, so that nobody has to wait for the echoes (up to 50 ms
 * per ping). It runs only while someone asks for the distance, and pauses 2 s after the last time.
 *
 * The sensor sits on the head, so each reading says where the head pointed. Pings are combined
 * (median of up to 3, which ignores an occasional bad one) only if they went in the same
 * direction: while the head turns, a reading is a single ping.
 *
 * To measure in directions of your choice, use ultrasonic.h directly.
 */

typedef struct {
    bool found;             /* false: no echo. That means unknown, not that the way is clear */
    int distance_mm;        /* only valid if found */
    int pan_deg, tilt_deg;  /* commanded head angles; after a big jump the head may still be moving */
    int64_t measured_us;    /* esp_timer time of the last ping */
} distance_reading_t;

/** Start the task; it sleeps until the first distance_monitor_get(). Call after ultrasonic_init(). */
esp_err_t distance_monitor_start(void);

/**
 * Latest reading, less than a second old. Also keeps the measuring going.
 * If there is none yet, waits up to `wait_ms` for it, then fails with ESP_ERR_NOT_FINISHED.
 * With `wait_ms` 0, call it at least every 2 s: the first call after a pause only starts the
 * measuring, so with rare calls every one would be such a first call and fail.
 * Other errors: the sensor couldn't be read, or the monitor isn't running (ESP_ERR_INVALID_STATE).
 */
esp_err_t distance_monitor_get(distance_reading_t *out, int wait_ms);
