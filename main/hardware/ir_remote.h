#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * The kit's IR remote: decodes its key presses (NEC protocol) and remembers the last one.
 */

typedef struct {
    uint16_t address;
    uint8_t command;
    const char *key;        /* button name, e.g. "plus"; NULL for unknown codes / other remotes */
    uint32_t repeats;       /* repeat codes since the press: ~one per 108 ms the key was held */
    uint32_t age_ms;        /* time since the last signal (press or repeat): small = still held */
} ir_remote_key_t;

/** Start receiving. */
esp_err_t ir_remote_init(void);

/** False if ir_remote_init() was not called or failed. */
bool ir_remote_ready(void);

/**
 * The last key press. Returns false if nothing has been received yet.
 * `*presses` (optional) counts new key presses since boot (repeats not included).
 */
bool ir_remote_last(ir_remote_key_t *key, uint32_t *presses);
