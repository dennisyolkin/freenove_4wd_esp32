#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#include "board.h"

/*
 * The car's 12 WS2812 RGB LEDs. Colours are stored as set and scaled by a global brightness
 * when sent, which limits the current (up to 60 mA per LED at full white).
 * The data pin is shared with the battery measurement: see leds_borrow_pin().
 */

#define LEDS_COUNT  BOARD_LEDS_COUNT

typedef struct {
    uint8_t r, g, b;
} leds_rgb_t;

/** Set up the LEDs, all off. Call after battery_init(), which configures the same pin for the ADC. */
esp_err_t leds_init(void);

/** False if leds_init() was not called or failed. */
bool leds_ready(void);

/** Set all LEDs. NULL keeps the colours; brightness < 0 keeps the brightness (0..BOARD_LEDS_BRIGHTNESS_MAX). */
esp_err_t leds_set(const leds_rgb_t colors[LEDS_COUNT], int brightness);

/** Current colours (as set, before brightness scaling) and brightness. */
void leds_get(leds_rgb_t colors[LEDS_COUNT], int *brightness);

/**
 * Hand the shared data pin to someone else (the battery ADC) and take it back. Between the two
 * calls no LED update is sent; leds_return_pin() re-sends the colours. No-ops if the LEDs are
 * not initialised.
 */
void leds_borrow_pin(void);
void leds_return_pin(void);
