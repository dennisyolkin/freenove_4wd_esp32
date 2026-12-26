#include "hardware/distance_monitor.h"

#include <limits.h>
#include <stdlib.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "hardware/servos.h"
#include "hardware/ultrasonic.h"

static const char *TAG = "distance_monitor";

#define TASK_STACK      3072
#define TASK_PRIORITY   2       /* low: a measurement can wait, driving can't */

#define PERIOD_MS       100
#define IDLE_AFTER_MS   2000    /* pause when nobody asked for this long */
#define MAX_AGE_MS      1000    /* older readings don't count */
#define WAIT_STEP_MS    10

#define MEDIAN_PINGS    3
#define NO_ECHO         INT_MAX /* sorts as farther than anything */

static TaskHandle_t s_task;
static SemaphoreHandle_t s_lock;        /* guards the variables below */
static distance_reading_t s_reading;
static esp_err_t s_err = ESP_ERR_NOT_FINISHED;  /* result of the last ping */
static int64_t s_last_asked_us;

/* The last pings in the current direction, oldest first. Used by the task only. */
static int s_pings[MEDIAN_PINGS];
static int s_ping_count;

static bool is_older(int64_t since_us, int ms)
{
    return esp_timer_get_time() - since_us > (int64_t)ms * 1000;
}

static void add_ping(int mm)
{
    if (s_ping_count == MEDIAN_PINGS) {
        for (int i = 1; i < MEDIAN_PINGS; i++) {
            s_pings[i - 1] = s_pings[i];
        }
        s_ping_count--;
    }
    s_pings[s_ping_count++] = mm;
}

static int compare_int(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

/* The middle value; of two pings the nearer one. NO_ECHO if most pings found nothing. */
static int median_ping(void)
{
    int sorted[MEDIAN_PINGS];
    for (int i = 0; i < s_ping_count; i++) {
        sorted[i] = s_pings[i];
    }
    qsort(sorted, s_ping_count, sizeof(sorted[0]), compare_int);
    return sorted[(s_ping_count - 1) / 2];
}

/* Ping once and update the reading. */
static void measure(void)
{
    servo_info_t pan, tilt;
    servos_get_info(SERVO_PAN, &pan);
    servos_get_info(SERVO_TILT, &tilt);
    /* No lock needed to read s_reading and s_err here: only this task writes them. */
    if (pan.angle_deg != s_reading.pan_deg || tilt.angle_deg != s_reading.tilt_deg) {
        s_ping_count = 0; /* another direction: the earlier pings say nothing about it */
    }

    int mm = 0;
    bool found = false;
    esp_err_t err = ultrasonic_measure_mm(&mm, &found);
    distance_reading_t reading = {
        .pan_deg = pan.angle_deg,
        .tilt_deg = tilt.angle_deg,
        .measured_us = esp_timer_get_time(),
    };
    if (err == ESP_OK) {
        add_ping(found ? mm : NO_ECHO);
        int median = median_ping();
        reading.found = median != NO_ECHO;
        reading.distance_mm = reading.found ? median : 0;
    } else {
        s_ping_count = 0;
        if (err != s_err) { /* log it once, not ten times a second */
            ESP_LOGE(TAG, "Can't measure: %s", esp_err_to_name(err));
        }
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_reading = reading;
    s_err = err;
    xSemaphoreGive(s_lock);
}

static void monitor_task(void *arg)
{
    for (;;) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        bool idle = is_older(s_last_asked_us, IDLE_AFTER_MS);
        xSemaphoreGive(s_lock);
        if (idle) {
            s_ping_count = 0;
            /* Sleep until distance_monitor_get() wakes us. If it just did, this returns at once. */
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        measure();
        vTaskDelay(pdMS_TO_TICKS(PERIOD_MS));
    }
}

esp_err_t distance_monitor_start(void)
{
    ESP_RETURN_ON_FALSE(ultrasonic_ready(), ESP_ERR_INVALID_STATE, TAG, "no ultrasonic sensor");
    ESP_RETURN_ON_FALSE(!s_task, ESP_ERR_INVALID_STATE, TAG, "already started");
    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "no memory for mutex");
    s_last_asked_us = INT64_MIN / 2; /* nobody asked yet */
    ESP_RETURN_ON_FALSE(xTaskCreate(monitor_task, "distance", TASK_STACK, NULL, TASK_PRIORITY, &s_task) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "task");
    return ESP_OK;
}

esp_err_t distance_monitor_get(distance_reading_t *out, int wait_ms)
{
    if (!s_task) {
        return ESP_ERR_INVALID_STATE;
    }
    for (;;) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_last_asked_us = esp_timer_get_time();
        *out = s_reading;
        esp_err_t err = is_older(s_reading.measured_us, MAX_AGE_MS) ? ESP_ERR_NOT_FINISHED : s_err;
        xSemaphoreGive(s_lock);
        xTaskNotifyGive(s_task); /* wakes the task if it pauses; otherwise harmless */

        if (err != ESP_ERR_NOT_FINISHED || wait_ms <= 0) {
            return err;
        }
        vTaskDelay(pdMS_TO_TICKS(WAIT_STEP_MS));
        wait_ms -= WAIT_STEP_MS;
    }
}
