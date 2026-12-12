#include "hardware/ultrasonic.h"

#include <limits.h>
#include <stdlib.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "hcsr04.h"

#include "board.h"

static const char *TAG = "ultrasonic";

/*
 * Sound travels ~343 m/s in air at 20 C = 0.343 mm/us. The Echo pulse is the round trip,
 * so distance_mm = echo_us * 0.343 / 2 = echo_us * 343 / 2000 (integer maths).
 */
#define SOUND_MM_PER_MS         343
#define MAX_RANGE_MM            4000    /* longer pulses are no real echo (the module gives up ~38 ms) */
#define ECHO_TIMEOUT_MS         50      /* > the module's own ~38 ms "no echo" pulse */
#define MIN_PING_INTERVAL_US    60000   /* let late echoes of the previous ping die out */
#define MEDIAN_MAX              5

static hcsr04_handle_t s_sensor;
static SemaphoreHandle_t s_lock;        /* guards s_last_ping_us: one caller pings at a time */
static int64_t s_last_ping_us;

esp_err_t ultrasonic_init(void)
{
    ESP_RETURN_ON_FALSE(!s_sensor, ESP_ERR_INVALID_STATE, TAG, "already initialised");
    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "no memory for mutex");

    const hcsr04_config_t config = {
        .trig_gpio = BOARD_ULTRASONIC_TRIG_GPIO,
        .echo_gpio = BOARD_ULTRASONIC_ECHO_GPIO,
        .timeout_ms = ECHO_TIMEOUT_MS,
    };
    ESP_RETURN_ON_ERROR(hcsr04_create(&config, &s_sensor), TAG, "HC-SR04");
    ESP_LOGI(TAG, "Ready (Trig GPIO%d, Echo GPIO%d)", BOARD_ULTRASONIC_TRIG_GPIO, BOARD_ULTRASONIC_ECHO_GPIO);
    return ESP_OK;
}

bool ultrasonic_ready(void)
{
    return s_sensor != NULL;
}

/* One ping, keeping the minimum gap since the previous one. Caller holds s_lock. */
static esp_err_t ping_locked(int *distance_mm, bool *found)
{
    int64_t wait_us = s_last_ping_us + MIN_PING_INTERVAL_US - esp_timer_get_time();
    if (wait_us > 0) {
        vTaskDelay(pdMS_TO_TICKS(wait_us / 1000 + 1)); /* sleep, don't spin */
    }

    uint32_t echo_us;
    esp_err_t err = hcsr04_measure(s_sensor, &echo_us);
    s_last_ping_us = esp_timer_get_time();

    *found = false;
    if (err == ESP_ERR_TIMEOUT) {
        return ESP_OK; /* no echo: nothing in range */
    }
    ESP_RETURN_ON_ERROR(err, TAG, "measure");

    int mm = (int)((uint64_t)echo_us * SOUND_MM_PER_MS / 2000);
    if (mm <= MAX_RANGE_MM) {
        *distance_mm = mm;
        *found = true;
    }
    return ESP_OK;
}

esp_err_t ultrasonic_measure_mm(int *distance_mm, bool *found)
{
    return ultrasonic_measure_median_mm(1, distance_mm, found);
}

static int compare_int(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

esp_err_t ultrasonic_measure_median_mm(int count, int *distance_mm, bool *found)
{
    ESP_RETURN_ON_FALSE(ultrasonic_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_FALSE(count >= 1 && count <= MEDIAN_MAX, ESP_ERR_INVALID_ARG, TAG, "count 1..%d", MEDIAN_MAX);

    /*
     * "No echo" counts as farther than anything, so it sorts to the end: one lost echo doesn't
     * hide a real object, but if most pings find nothing, the median is "nothing found".
     */
    int values[MEDIAN_MAX];
    esp_err_t err = ESP_OK;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    for (int i = 0; i < count && err == ESP_OK; i++) {
        bool hit;
        int mm = 0;
        err = ping_locked(&mm, &hit);
        values[i] = hit ? mm : INT_MAX;
    }
    xSemaphoreGive(s_lock);
    ESP_RETURN_ON_ERROR(err, TAG, "ping");

    qsort(values, count, sizeof(values[0]), compare_int);
    int median = values[count / 2];
    *found = median != INT_MAX;
    *distance_mm = *found ? median : 0;
    return ESP_OK;
}
