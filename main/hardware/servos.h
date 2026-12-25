#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "pca9685.h"

/*
 * The two hobby servos of the pan-tilt head, driven through the PCA9685.
 *
 * Servos are open loop from our side: they get a target angle but never report back,
 * so the angle here is the last *commanded* one. A move takes up to a few hundred ms.
 */

typedef enum {
    SERVO_PAN,   /* 0 = left, 180 = right, seen from behind the car */
    SERVO_TILT,  /* bigger = further up */
    SERVO_COUNT
} servo_id_t;

typedef struct {
    const char *name;   /* "pan", "tilt" */
    int min_deg;
    int max_deg;
    int angle_deg;      /* last commanded angle */
} servo_info_t;

/** Take control of the servos on `pwm` (shared PCA9685) and move them to their home angle. */
esp_err_t servos_init(pca9685_handle_t pwm);

/** False if servos_init() was not called or failed. */
bool servos_ready(void);

/** Move a servo. Fails with ESP_ERR_INVALID_ARG if the angle is outside its limits. */
esp_err_t servos_set(servo_id_t servo, int angle_deg);

/** Name, limits and last commanded angle of a servo. */
void servos_get_info(servo_id_t servo, servo_info_t *info);

/** Look up a servo by name; returns false if there is none. */
bool servos_find(const char *name, servo_id_t *servo);
