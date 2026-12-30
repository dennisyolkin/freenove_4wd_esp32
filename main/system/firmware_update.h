#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

/*
 * Installing a new firmware version while the car runs, and going back if the new one is bad.
 *
 * Flash has two app slots. The new image goes into the one that isn't running; only when it is
 * complete and its signature is right does the car switch to it. Until then the current version
 * stays, whatever goes wrong.
 *
 * A freshly installed version is on probation. Unless firmware_confirm() is called within
 * FIRMWARE_CONFIRM_TIMEOUT_MIN, or if the car restarts before that, the previous version comes back.
 */

#define FIRMWARE_CONFIRM_TIMEOUT_MIN 5

/** Start the probation if this is the first run of a new version. Call this early in app_main(). */
esp_err_t firmware_update_init(void);

/** False while this version is on probation. */
bool firmware_confirmed(void);

/** This version works: keep it. Cheap, returns at once, and may be called again and again. */
void firmware_confirm(void);

/** Bytes at the start of an image that firmware_check_header() needs. */
#define FIRMWARE_HEADER_LEN 288

/** NULL if an image that starts like this is firmware for this car, else what is wrong with it. */
const char *firmware_check_header(const void *data, size_t len);

/** The largest image that fits. */
size_t firmware_max_size(void);

/**
 * Write an image: begin, write as often as needed, then finish or abort. One update at a time.
 *
 * begin() stops the wheels and the buzzer, and pauses the camera until abort() or a failed finish().
 * After a successful finish() the new version starts with the next restart; the camera stays off.
 */
esp_err_t firmware_begin(void);
/** True from begin() until abort(), a failed finish() or the restart. Don't start any movement then. */
bool firmware_updating(void);
esp_err_t firmware_write(const void *data, size_t len);
/** ESP_ERR_OTA_VALIDATE_FAILED: the image is damaged, or not signed with our key. */
esp_err_t firmware_finish(void);
void firmware_abort(void);
