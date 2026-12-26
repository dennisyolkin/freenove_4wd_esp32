#include "hardware/battery_monitor.h"

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "board.h"
#include "hardware/battery.h"
#include "hardware/buzzer.h"
#include "hardware/motors.h"

static const char *TAG = "battery_monitor";

#define TASK_STACK          3072
#define TASK_PRIORITY       2       /* low: a measurement can wait, driving can't */

#define PERIOD_MS           500
#define AVERAGE_WEIGHT      4       /* each measurement moves the average by 1/4 of the difference */

/* How long the average must stay beyond a limit; shorter dips (starting, turning) don't count. */
#define LOW_AFTER_MS        10000
#define EMPTY_AFTER_MS      3000
#define RECOVERED_AFTER_MS  10000

#define REMINDER_MS         30000
#define BEEP_HZ             2000    /* the buzzer is loudest here */

static SemaphoreHandle_t s_lock;    /* guards s_status and s_status_err; written by the task only */
static battery_status_t s_status;
static esp_err_t s_status_err;

/* How long the voltage has been beyond each limit without a break. */
static int s_low_ms, s_empty_ms, s_recovered_ms;
static int s_since_reminder_ms;

static void beep_low(void)
{
    static const buzzer_note_t notes[] = { { BEEP_HZ, 150 }, { 0, 100 }, { BEEP_HZ, 150 } };
    if (buzzer_ready()) {
        buzzer_play(notes, sizeof(notes) / sizeof(notes[0]));
    }
}

static void beep_empty(void)
{
    static const buzzer_note_t note = { BEEP_HZ, 600 };
    if (buzzer_ready()) {
        buzzer_play(&note, 1);
    }
}

/* Decide the next state from the averaged voltage. Called once per period. */
static battery_state_t next_state(battery_state_t state, int voltage_mv)
{
    s_low_ms = voltage_mv < BOARD_BATTERY_LOW_MV ? s_low_ms + PERIOD_MS : 0;
    s_empty_ms = voltage_mv < BOARD_BATTERY_EMPTY_MV ? s_empty_ms + PERIOD_MS : 0;
    s_recovered_ms = voltage_mv > BOARD_BATTERY_RECOVERED_MV ? s_recovered_ms + PERIOD_MS : 0;

    if (state != BATTERY_OK && s_recovered_ms >= RECOVERED_AFTER_MS) {
        return BATTERY_OK;
    }
    if (s_empty_ms >= EMPTY_AFTER_MS) {
        return BATTERY_EMPTY;
    }
    if (state == BATTERY_OK && s_low_ms >= LOW_AFTER_MS) {
        return BATTERY_LOW;
    }
    return state;
}

/* Act on a new state, and repeat the reminder while the battery is empty. */
static void act(battery_state_t old, battery_state_t state, int voltage_mv)
{
    if (state != old) {
        if (motors_ready()) {
            motors_set_blocked(state == BATTERY_EMPTY);
        }
        s_since_reminder_ms = 0;
        switch (state) {
        case BATTERY_OK:
            ESP_LOGI(TAG, "Battery fine again (%d mV)", voltage_mv);
            break;
        case BATTERY_LOW:
            ESP_LOGW(TAG, "Battery low (%d mV), charge it soon", voltage_mv);
            beep_low();
            break;
        case BATTERY_EMPTY:
            ESP_LOGE(TAG, "Battery empty (%d mV): motors blocked, switch the car off", voltage_mv);
            beep_empty();
            break;
        }
    } else if (state == BATTERY_EMPTY) {
        s_since_reminder_ms += PERIOD_MS;
        if (s_since_reminder_ms >= REMINDER_MS) {
            s_since_reminder_ms = 0;
            beep_empty();
        }
    }
}

/* Measure, and update the state. */
static void check(void)
{
    battery_status_t status = s_status; /* no lock needed: only this task writes it */
    battery_reading_t reading;
    esp_err_t err = battery_read(&reading);

    if (err == ESP_OK) {
        if (reading.present) {
            /* Start the average with the first measurement after the battery was switched on. */
            status.voltage_mv = status.present
                ? status.voltage_mv + (reading.voltage_mv - status.voltage_mv) / AVERAGE_WEIGHT
                : reading.voltage_mv;
            status.state = next_state(status.state, status.voltage_mv);
        } else {
            status.voltage_mv = reading.voltage_mv;
            status.state = BATTERY_OK;
            s_low_ms = s_empty_ms = s_recovered_ms = 0;
        }
        status.present = reading.present;
        status.percent = reading.present ? battery_percent(status.voltage_mv) : 0;
        act(s_status.state, status.state, status.voltage_mv);
    } else if (s_status_err == ESP_OK) { /* log it once, not twice a second */
        ESP_LOGE(TAG, "Can't measure the battery: %s", esp_err_to_name(err));
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_status = status;
    s_status_err = err;
    xSemaphoreGive(s_lock);
}

static void monitor_task(void *arg)
{
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(PERIOD_MS));
        check();
    }
}

esp_err_t battery_monitor_start(void)
{
    ESP_RETURN_ON_FALSE(battery_ready(), ESP_ERR_INVALID_STATE, TAG, "no battery measurement");
    ESP_RETURN_ON_FALSE(!s_lock, ESP_ERR_INVALID_STATE, TAG, "already started");
    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "no memory for mutex");

    check(); /* so that a status is available at once */
    ESP_RETURN_ON_FALSE(xTaskCreate(monitor_task, "battery", TASK_STACK, NULL, TASK_PRIORITY, NULL) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "task");
    ESP_LOGI(TAG, "Low below %d mV, empty below %d mV", BOARD_BATTERY_LOW_MV, BOARD_BATTERY_EMPTY_MV);
    return ESP_OK;
}

esp_err_t battery_monitor_get(battery_status_t *out)
{
    if (!s_lock) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *out = s_status;
    esp_err_t err = s_status_err;
    xSemaphoreGive(s_lock);
    return err;
}
