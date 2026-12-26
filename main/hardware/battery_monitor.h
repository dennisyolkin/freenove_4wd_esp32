#pragma once

#include <stdbool.h>

#include "esp_err.h"

/*
 * Watches the battery in the background and protects it: the kit's cells have no protection circuit
 * of their own, and are damaged when they are drained too far.
 *
 *   LOW    two beeps, once
 *   EMPTY  the motors are stopped and blocked, and a beep every 30 s asks to switch the car off:
 *          the firmware can't do that, and the electronics keep draining the battery
 *
 * The limits are in board.h. Only a charged battery, a restart or USB power alone ends a state: the
 * voltage also recovers when the motors stop, and the car would start and stop over and over.
 */

typedef enum {
    BATTERY_OK,
    BATTERY_LOW,
    BATTERY_EMPTY,
} battery_state_t;

typedef struct {
    bool present;           /* false: battery switched off or the car runs on USB only */
    int voltage_mv;         /* averaged over about 2 s, to smooth the dips while driving */
    int percent;            /* rough state of charge, see battery_percent() */
    battery_state_t state;
} battery_status_t;

/** Start watching. Call after battery_init(), and after motors_init() and buzzer_init() if used. */
esp_err_t battery_monitor_start(void);

/** Latest status. Fails if the monitor isn't running or the last measurement failed. */
esp_err_t battery_monitor_get(battery_status_t *out);
