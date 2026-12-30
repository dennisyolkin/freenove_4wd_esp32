#include "hardware/camera.h"

#include "esp_camera.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "board.h"

static const char *TAG = "camera";

#define FRAME_SIZE          FRAMESIZE_VGA   /* 640 x 480 */
#define FRAME_BUFFERS       2               /* one being filled by DMA while the other is read */
#define CAMERA_IDLE_STOP_MS 30000           /* stop after this long without a capture */
#define IDLE_CHECK_MS       1000
#define PAUSE_WAIT_MS       1000            /* for frames being sent */
#define PAUSE_POLL_MS       10
/* Frames thrown away after a start while auto-exposure settles: the first two come out nearly
 * black, the third is close, and from about the fourth on the exposure is stable (~0.1 s each). */
#define WARMUP_FRAMES       4

static const camera_config_t CONFIG = {
    .pin_pwdn = -1,
    .pin_reset = -1,
    .pin_xclk = BOARD_CAMERA_XCLK_GPIO,
    .pin_sccb_sda = BOARD_CAMERA_SIOD_GPIO,
    .pin_sccb_scl = BOARD_CAMERA_SIOC_GPIO,
    .pin_d0 = BOARD_CAMERA_D0_GPIO,
    .pin_d1 = BOARD_CAMERA_D1_GPIO,
    .pin_d2 = BOARD_CAMERA_D2_GPIO,
    .pin_d3 = BOARD_CAMERA_D3_GPIO,
    .pin_d4 = BOARD_CAMERA_D4_GPIO,
    .pin_d5 = BOARD_CAMERA_D5_GPIO,
    .pin_d6 = BOARD_CAMERA_D6_GPIO,
    .pin_d7 = BOARD_CAMERA_D7_GPIO,
    .pin_vsync = BOARD_CAMERA_VSYNC_GPIO,
    .pin_href = BOARD_CAMERA_HREF_GPIO,
    .pin_pclk = BOARD_CAMERA_PCLK_GPIO,
    .xclk_freq_hz = BOARD_CAMERA_XCLK_HZ,
    .ledc_timer = BOARD_CAMERA_LEDC_TIMER,
    .ledc_channel = BOARD_CAMERA_LEDC_CHANNEL,
    .pixel_format = PIXFORMAT_JPEG, /* compressed by the sensor, not by the ESP32 */
    .frame_size = FRAME_SIZE,
    .jpeg_quality = BOARD_CAMERA_JPEG_QUALITY,
    .fb_count = FRAME_BUFFERS,
    .fb_location = CAMERA_FB_IN_PSRAM,
    /* Keep capturing and overwrite old frames: a snapshot is never stale.
     * (GRAB_WHEN_EMPTY would hand out a frame captured whenever the buffer was last freed.) */
    .grab_mode = CAMERA_GRAB_LATEST,
};

/*
 * State, guarded by s_lock (except in camera_get_info()): an HTTP task may capture while the idle task wants to stop.
 * A frame being sent still lives in the driver's buffer, so the camera must not stop while
 * s_frames_out > 0.
 */
static SemaphoreHandle_t s_lock;
static bool s_available;
static bool s_running;
static int s_pauses; /* camera_pause() calls without their camera_resume() yet */
static int s_frames_out;
static int64_t s_last_used_us;
static const char *s_sensor_name = "unknown";

static esp_err_t start_locked(void)
{
    if (s_running) {
        return ESP_OK;
    }
    const int64_t t0 = esp_timer_get_time();

    /* Probes the sensor over SCCB, allocates the frame buffers and starts XCLK, I2S and DMA.
     * From the second start on, the GPIO driver logs "GPIO isr service already installed": the
     * camera driver re-installs that shared service on every start and ignores the result. */
    esp_err_t err = esp_camera_init(&CONFIG);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "start failed: %s (0x%x)", esp_err_to_name(err), err);
        return err; /* esp_camera_init() has already released what it allocated */
    }

    sensor_t *sensor = esp_camera_sensor_get();
    const camera_sensor_info_t *info = esp_camera_sensor_get_info(&sensor->id);
    if (info) {
        s_sensor_name = info->name;
    }
    /* Registers are lost when the driver resets the sensor, so apply them on every start. */
    sensor->set_vflip(sensor, BOARD_CAMERA_VFLIP);
    sensor->set_hmirror(sensor, BOARD_CAMERA_HMIRROR);

    for (int i = 0; i < WARMUP_FRAMES; i++) {
        camera_fb_t *fb = esp_camera_fb_get();
        if (fb) {
            esp_camera_fb_return(fb);
        }
    }

    s_running = true;
    s_last_used_us = esp_timer_get_time();
    ESP_LOGI(TAG, "%s started in %lld ms", s_sensor_name, (s_last_used_us - t0) / 1000);
    return ESP_OK;
}

static esp_err_t stop_locked(void)
{
    if (!s_running) {
        return ESP_OK;
    }
    if (s_frames_out > 0) {
        return ESP_ERR_INVALID_STATE;
    }
    /* Stops XCLK and DMA, frees frame buffers and the camera task, releases the SCCB bus. */
    esp_err_t err = esp_camera_deinit();
    s_running = false;
    ESP_LOGI(TAG, "stopped");
    return err;
}

/* Take s_lock for using the camera; waits while it is paused. */
static void lock_for_use(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    while (s_pauses > 0) {
        xSemaphoreGive(s_lock);
        vTaskDelay(pdMS_TO_TICKS(PAUSE_POLL_MS));
        xSemaphoreTake(s_lock, portMAX_DELAY);
    }
}

static void idle_task(void *arg)
{
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(IDLE_CHECK_MS));
        xSemaphoreTake(s_lock, portMAX_DELAY);
        const bool idle = (esp_timer_get_time() - s_last_used_us) / 1000 >= CAMERA_IDLE_STOP_MS;
        if (s_running && s_frames_out == 0 && idle) {
            stop_locked();
        }
        xSemaphoreGive(s_lock);
    }
}

esp_err_t camera_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "mutex");

    /* One start/stop cycle tells whether a sensor is connected; it stays off until used. */
    ESP_RETURN_ON_ERROR(start_locked(), TAG, "no camera");
    stop_locked();
    s_available = true;

    ESP_RETURN_ON_FALSE(xTaskCreate(idle_task, "cam_idle", 3072, NULL, 2, NULL) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "idle task");
    ESP_LOGI(TAG, "%s available, stops after %d s idle", s_sensor_name, CAMERA_IDLE_STOP_MS / 1000);
    return ESP_OK;
}

bool camera_available(void)
{
    return s_available;
}

esp_err_t camera_get_info(camera_info_t *info)
{
    if (!s_available) {
        return ESP_ERR_INVALID_STATE;
    }
    /*
     * Without s_lock, which is held for about a second while the camera starts: the web server's task
     * asks this. Only two values here ever change, each is read in one piece, and they don't
     * depend on each other.
     *
     * While stopped there is no sensor to ask: report the configuration it will start with.
     */
    *info = (camera_info_t){
        .sensor = s_sensor_name,
        .running = s_running,
        .width = resolution[FRAME_SIZE].width,
        .height = resolution[FRAME_SIZE].height,
        .jpeg_quality = BOARD_CAMERA_JPEG_QUALITY,
        .vflip = BOARD_CAMERA_VFLIP,
        .hmirror = BOARD_CAMERA_HMIRROR,
    };
    return ESP_OK;
}

esp_err_t camera_start(void)
{
    if (!s_available) {
        return ESP_ERR_INVALID_STATE;
    }
    lock_for_use();
    esp_err_t err = start_locked();
    xSemaphoreGive(s_lock);
    return err;
}

esp_err_t camera_stop(void)
{
    if (!s_available) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = stop_locked();
    xSemaphoreGive(s_lock);
    return err;
}

esp_err_t camera_pause(void)
{
    if (!s_available) {
        return ESP_OK; /* nothing can run */
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_pauses++; /* no new captures from here on */
    esp_err_t err = stop_locked();
    for (int waited = 0; err == ESP_ERR_INVALID_STATE && waited < PAUSE_WAIT_MS; waited += PAUSE_POLL_MS) {
        xSemaphoreGive(s_lock); /* camera_release() needs it */
        vTaskDelay(pdMS_TO_TICKS(PAUSE_POLL_MS));
        xSemaphoreTake(s_lock, portMAX_DELAY);
        err = stop_locked();
    }
    if (err != ESP_OK) {
        s_pauses--;
    }
    xSemaphoreGive(s_lock);
    return err == ESP_ERR_INVALID_STATE ? ESP_ERR_TIMEOUT : err;
}

void camera_resume(void)
{
    if (!s_available) {
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_pauses--; /* at 0, the next capture starts the camera again */
    xSemaphoreGive(s_lock);
}

esp_err_t camera_capture(camera_frame_t *frame)
{
    if (!s_available) {
        return ESP_ERR_INVALID_STATE;
    }
    lock_for_use();
    esp_err_t err = start_locked();
    camera_fb_t *fb = NULL;
    if (err == ESP_OK) {
        fb = esp_camera_fb_get(); /* waits for the next complete frame if none is ready */
        err = fb ? ESP_OK : ESP_ERR_TIMEOUT;
    }
    if (fb) {
        s_frames_out++;
        s_last_used_us = esp_timer_get_time();
        *frame = (camera_frame_t){
            .data = fb->buf,
            .len = fb->len,
            .width = fb->width,
            .height = fb->height,
            .handle = fb,
        };
    }
    xSemaphoreGive(s_lock);
    return err;
}

void camera_release(camera_frame_t *frame)
{
    if (!frame->handle) {
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_camera_fb_return(frame->handle); /* the buffer goes back to the DMA */
    frame->handle = NULL;
    s_frames_out--;
    s_last_used_us = esp_timer_get_time(); /* idle time counts from the end of the send */
    xSemaphoreGive(s_lock);
}
