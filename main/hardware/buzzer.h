#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * The passive buzzer: it sounds only while fed a square wave, whose frequency is the pitch
 * (loudest near its 2 kHz resonance). A melody is a sequence of notes, played in the
 * background: buzzer_play() returns immediately.
 */

#define BUZZER_MAX_NOTES        32
#define BUZZER_FREQ_MIN_HZ      50
#define BUZZER_FREQ_MAX_HZ      10000
#define BUZZER_NOTE_MIN_MS      10
#define BUZZER_NOTE_MAX_MS      5000
#define BUZZER_TOTAL_MAX_MS     10000

typedef struct {
    uint16_t freq_hz;       /* 0 = pause, else BUZZER_FREQ_MIN_HZ..BUZZER_FREQ_MAX_HZ */
    uint16_t duration_ms;   /* BUZZER_NOTE_MIN_MS..BUZZER_NOTE_MAX_MS */
} buzzer_note_t;

/** Set up LEDC on the buzzer pin, silent. */
esp_err_t buzzer_init(void);

/** False if buzzer_init() was not called or failed. */
bool buzzer_ready(void);

/**
 * Start playing `count` notes, replacing whatever is playing. Returns at once.
 * ESP_ERR_INVALID_ARG if a note or the total length is out of range.
 */
esp_err_t buzzer_play(const buzzer_note_t *notes, size_t count);

/**
 * Sound one tone for `duration_ms`, replacing whatever is playing. Calling it again with the same
 * tone before it ends only extends it, without a gap. For a horn that sounds while a button is held.
 */
esp_err_t buzzer_hold(uint16_t freq_hz, uint16_t duration_ms);

/** Stop playing immediately. */
esp_err_t buzzer_stop(void);

/** True while a melody is playing. */
bool buzzer_playing(void);
