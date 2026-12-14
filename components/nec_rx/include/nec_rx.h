#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * Receiver for IR remotes using the NEC protocol.
 *
 * An IR receiver module strips the 38 kHz carrier and outputs bursts (low) and gaps (high).
 * The ESP32's RMT peripheral records their lengths in hardware; a task of this driver decodes
 * them and calls a callback for every valid frame:
 *   leader 9 ms + 4.5 ms, 32 bits (address, ~address, command, ~command, LSB first), end burst.
 * While a key is held the remote sends only a short "repeat" code every ~108 ms; it is reported
 * with the command of the frame it follows.
 */

typedef struct {
    uint16_t address;   /* 8-bit address, or 16 bits for "extended NEC" remotes */
    uint8_t command;
    bool repeat;        /* true: key still held (repeat code), false: new key press */
} nec_rx_event_t;

/** Called from the driver's task (not an interrupt): keep it short, don't block for long. */
typedef void (*nec_rx_callback_t)(const nec_rx_event_t *event, void *ctx);

typedef struct {
    int gpio;                   /* receiver module output (idles high) */
    nec_rx_callback_t callback;
    void *ctx;
} nec_rx_config_t;

/** Set up the RMT receive channel and start the decoding task. */
esp_err_t nec_rx_start(const nec_rx_config_t *config);
