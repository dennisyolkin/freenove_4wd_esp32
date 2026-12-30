#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * Camera on the ESP32 board's DVP connector, via the esp32-camera driver.
 *
 * The sensor compresses each frame to JPEG itself; the driver copies it by DMA into one of two
 * frame buffers in PSRAM and keeps capturing ("grab latest"), so a capture returns a fresh frame.
 *
 * The camera only runs while it is used. camera_capture() starts it if needed (~0.3 s), and it
 * stops itself after CAMERA_IDLE_STOP_MS without captures: no clock, no DMA, no frame buffers.
 */

typedef struct {
    const char *sensor; /* e.g. "OV2640" */
    bool running;       /* false while stopped to save power */
    int width;
    int height;
    int jpeg_quality;   /* 0..63, lower = better */
    bool vflip;
    bool hmirror;
} camera_info_t;

/* One captured JPEG frame; hand it back with camera_release() as soon as it has been sent. */
typedef struct {
    const uint8_t *data;
    size_t len;
    int width;
    int height;
    void *handle; /* driver's frame buffer, opaque to callers */
} camera_frame_t;

/* Detects the sensor (one start/stop cycle) and starts the idle watchdog. */
esp_err_t camera_init(void);

/* True if a sensor was detected at init; the camera may still be stopped. */
bool camera_available(void);
/* Never waits, not even while the camera is starting. */
esp_err_t camera_get_info(camera_info_t *info);

/* Explicit control. Both are idempotent; stop fails while a frame is held (ESP_ERR_INVALID_STATE). */
esp_err_t camera_start(void);
esp_err_t camera_stop(void);

/*
 * Stop the camera and hold back captures until camera_resume(). Call this before erasing flash: code
 * in flash can't run meanwhile, and the camera driver, whose interrupts keep coming, then often
 * crashes the car. A live stream only pauses. Waits up to 1 s for frames being sent; on failure
 * (ESP_ERR_TIMEOUT) nothing is paused. Each successful pause needs its own resume.
 */
esp_err_t camera_pause(void);
void camera_resume(void);

/* Starts the camera if needed, then blocks until a frame is available (about one frame time). */
esp_err_t camera_capture(camera_frame_t *frame);
void camera_release(camera_frame_t *frame);
