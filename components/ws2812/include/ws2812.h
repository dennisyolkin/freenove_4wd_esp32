#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * Driver for a chain of WS2812 RGB LEDs on one data pin.
 *
 * Each LED takes 24 bits (green, red, blue; MSB first) and passes the rest on to the next one.
 * A bit is a pulse: 0 = 0.3 us high + 0.9 us low, 1 = 0.9 us high + 0.3 us low. A low line for
 * > 280 us latches the new colours. The ESP32's RMT peripheral generates these pulses.
 * Not thread-safe: the caller serialises access.
 */

typedef struct ws2812 *ws2812_handle_t;

typedef struct {
    int gpio;
    size_t led_count;
} ws2812_config_t;

esp_err_t ws2812_create(const ws2812_config_t *config, ws2812_handle_t *out);

/** Send `led_count` colours, each {red, green, blue}. Blocks until sent (~30 us per LED + latch). */
esp_err_t ws2812_write(ws2812_handle_t dev, const uint8_t (*rgb)[3]);

/**
 * Stop driving the data pin, so another function (e.g. the ADC) can use it. The LEDs keep their
 * colours. ws2812_restore_pin() takes it back; send the colours again afterwards.
 */
esp_err_t ws2812_release_pin(ws2812_handle_t dev);
esp_err_t ws2812_restore_pin(ws2812_handle_t dev);
