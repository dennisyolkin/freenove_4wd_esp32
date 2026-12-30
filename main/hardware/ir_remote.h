#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * The kit's IR remote: decodes its key presses (NEC protocol), reports them and remembers the last one.
 */

/* The buttons, named after their labels. */
typedef enum {
    IR_KEY_POWER, IR_KEY_MENU,
    IR_KEY_TEST,  IR_KEY_PLUS,  IR_KEY_BACK,
    IR_KEY_PREV,  IR_KEY_PLAY,  IR_KEY_NEXT,
    IR_KEY_0,     IR_KEY_MINUS, IR_KEY_C,
    IR_KEY_1,     IR_KEY_2,     IR_KEY_3,
    IR_KEY_4,     IR_KEY_5,     IR_KEY_6,
    IR_KEY_7,     IR_KEY_8,     IR_KEY_9,
    IR_KEY_COUNT
} ir_key_t;

/**
 * Called for every signal of a known key: once when it is pressed, then with `repeat` every ~108 ms
 * while it is held. Runs in the receiver's task: don't block for long. There is no "released" event.
 */
typedef void (*ir_remote_callback_t)(ir_key_t key, bool repeat);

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

/** Report keys to `callback` from now on. There is only one; a new one replaces it. */
void ir_remote_on_key(ir_remote_callback_t callback);

/**
 * The last key press. Returns false if nothing has been received yet.
 * `*presses` (optional) counts new key presses since boot (repeats not included).
 */
bool ir_remote_last(ir_remote_key_t *key, uint32_t *presses);
