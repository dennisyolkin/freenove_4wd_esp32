#include "hardware/motors.h"

#include <stdlib.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "board.h"

static const char *TAG = "motors";

typedef struct {
    uint8_t in1;        /* PCA9685 channel: pulsing it drives forward */
    uint8_t in2;        /* PCA9685 channel: pulsing it drives in reverse */
    int8_t direction;   /* +1, or -1 to correct a motor that is wired/mounted reversed */
} motor_hw_t;

static const motor_hw_t MOTORS[MOTOR_COUNT] = {
    [MOTOR_M1] = { BOARD_MOTOR_M1_IN1, BOARD_MOTOR_M1_IN2, BOARD_MOTOR_M1_DIRECTION },
    [MOTOR_M2] = { BOARD_MOTOR_M2_IN1, BOARD_MOTOR_M2_IN2, BOARD_MOTOR_M2_DIRECTION },
    [MOTOR_M3] = { BOARD_MOTOR_M3_IN1, BOARD_MOTOR_M3_IN2, BOARD_MOTOR_M3_DIRECTION },
    [MOTOR_M4] = { BOARD_MOTOR_M4_IN1, BOARD_MOTOR_M4_IN2, BOARD_MOTOR_M4_DIRECTION },
};

static pca9685_handle_t s_pwm;
static SemaphoreHandle_t s_lock;        /* guards the variables below and PCA9685 writes */
static esp_timer_handle_t s_stop_timer; /* one-shot: stops the motors when a command expires */
static int s_speeds[MOTOR_COUNT];
static bool s_blocked;                  /* no movement allowed, see motors_set_blocked() */
static int64_t s_deadline_us;           /* when the current command expires (esp_timer time) */

/* Percent (1..100) -> PCA9685 duty above the dead zone (BOARD_MOTOR_MIN_DUTY..4096). */
static uint16_t percent_to_duty(int percent)
{
    if (percent <= 0) {
        return 0;
    }
    const int span = PCA9685_DUTY_MAX - BOARD_MOTOR_MIN_DUTY;
    return BOARD_MOTOR_MIN_DUTY + (span * (percent - 1)) / (MOTORS_SPEED_MAX - 1);
}

/* Set one motor's H-bridge inputs. Both inputs are written in one I2C transaction. */
static esp_err_t apply_motor(motor_id_t id, int speed)
{
    const motor_hw_t *m = &MOTORS[id];
    int signed_speed = speed * m->direction;

    uint16_t duty_in1 = signed_speed > 0 ? percent_to_duty(signed_speed) : 0;
    uint16_t duty_in2 = signed_speed < 0 ? percent_to_duty(-signed_speed) : 0;

    /* The pair is written starting at the lower channel number. */
    if (m->in2 == m->in1 + 1) {
        return pca9685_set_duty_pair(s_pwm, m->in1, duty_in1, duty_in2);
    }
    return pca9685_set_duty_pair(s_pwm, m->in2, duty_in2, duty_in1);
}

static bool is_moving(const int speeds[MOTOR_COUNT])
{
    for (int i = 0; i < MOTOR_COUNT; i++) {
        if (speeds[i] != 0) {
            return true;
        }
    }
    return false;
}

/* (Re)arm the auto-stop timer. Caller holds s_lock. */
static void start_stop_timer_locked(uint32_t duration_ms)
{
    esp_timer_stop(s_stop_timer); /* fails harmlessly if the timer isn't running */
    s_deadline_us = esp_timer_get_time() + (int64_t)duration_ms * 1000;
    esp_timer_start_once(s_stop_timer, (uint64_t)duration_ms * 1000);
}

/* Apply speeds to all motors and (re)arm the auto-stop timer. Caller holds s_lock. */
static esp_err_t apply_locked(const int speeds[MOTOR_COUNT], uint32_t duration_ms)
{
    esp_err_t result = ESP_OK;
    for (int i = 0; i < MOTOR_COUNT; i++) {
        esp_err_t err = apply_motor(i, speeds[i]);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "M%d: %s", i + 1, esp_err_to_name(err));
            result = err;
        }
        s_speeds[i] = speeds[i];
    }

    if (is_moving(speeds)) {
        start_stop_timer_locked(duration_ms);
    } else {
        esp_timer_stop(s_stop_timer);
    }

    if (result != ESP_OK) {
        /* Don't leave the car half-driving after a failed write. */
        pca9685_all_off(s_pwm);
        for (int i = 0; i < MOTOR_COUNT; i++) {
            s_speeds[i] = 0;
        }
    }
    return result;
}

static esp_err_t apply(const int speeds[MOTOR_COUNT], uint32_t duration_ms)
{
    ESP_RETURN_ON_FALSE(motors_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    for (int i = 0; i < MOTOR_COUNT; i++) {
        ESP_RETURN_ON_FALSE(abs(speeds[i]) <= MOTORS_SPEED_MAX, ESP_ERR_INVALID_ARG, TAG, "speed out of range");
    }
    ESP_RETURN_ON_FALSE(duration_ms > 0 && duration_ms <= MOTORS_DURATION_MAX_MS, ESP_ERR_INVALID_ARG,
                        TAG, "duration out of range");

    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = s_blocked && is_moving(speeds) ? ESP_ERR_NOT_ALLOWED : apply_locked(speeds, duration_ms);
    xSemaphoreGive(s_lock);
    return err;
}

/*
 * Runs in the esp_timer task when a command expires. A new command may have been
 * accepted just before we got the lock; the deadline check ignores this stale expiry.
 */
static void on_stop_timer(void *arg)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (esp_timer_get_time() >= s_deadline_us) {
        static const int stopped[MOTOR_COUNT] = { 0 };
        apply_locked(stopped, 0);
        ESP_LOGI(TAG, "Command expired, motors stopped");
    }
    xSemaphoreGive(s_lock);
}

esp_err_t motors_init(pca9685_handle_t pwm)
{
    ESP_RETURN_ON_FALSE(pwm, ESP_ERR_INVALID_ARG, TAG, "pwm is NULL");
    ESP_RETURN_ON_FALSE(!s_pwm, ESP_ERR_INVALID_STATE, TAG, "already initialised");

    /* Each motor's IN1/IN2 must be neighbouring channels, so both change in one transaction. */
    for (int i = 0; i < MOTOR_COUNT; i++) {
        ESP_RETURN_ON_FALSE(abs(MOTORS[i].in1 - MOTORS[i].in2) == 1, ESP_ERR_INVALID_ARG,
                            TAG, "M%d channels are not adjacent", i + 1);
    }

    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "no memory for mutex");

    const esp_timer_create_args_t timer_args = {
        .callback = on_stop_timer,
        .name = "motors_stop",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_stop_timer), TAG, "create timer");

    s_pwm = pwm;
    static const int stopped[MOTOR_COUNT] = { 0 };
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = apply_locked(stopped, 0);
    xSemaphoreGive(s_lock);

    ESP_LOGI(TAG, "Ready (dead zone below duty %d/%d)", BOARD_MOTOR_MIN_DUTY, PCA9685_DUTY_MAX);
    return err;
}

bool motors_ready(void)
{
    return s_pwm != NULL;
}

esp_err_t motors_set_blocked(bool blocked)
{
    ESP_RETURN_ON_FALSE(motors_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    static const int stopped[MOTOR_COUNT] = { 0 };
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_blocked = blocked;
    esp_err_t err = blocked ? apply_locked(stopped, 0) : ESP_OK;
    xSemaphoreGive(s_lock);
    return err;
}

esp_err_t motors_set_sides(int left, int right, uint32_t duration_ms)
{
    const int speeds[MOTOR_COUNT] = { left, left, right, right };
    return apply(speeds, duration_ms);
}

esp_err_t motors_extend_sides(int left, int right, uint32_t duration_ms)
{
    ESP_RETURN_ON_FALSE(motors_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_FALSE(duration_ms > 0 && duration_ms <= MOTORS_DURATION_MAX_MS, ESP_ERR_INVALID_ARG,
                        TAG, "duration out of range");
    const int speeds[MOTOR_COUNT] = { left, left, right, right };

    /* Compared under the lock: nobody can stop the car between the check and the extension. */
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool same = is_moving(speeds) && memcmp(speeds, s_speeds, sizeof(s_speeds)) == 0;
    if (same) {
        start_stop_timer_locked(duration_ms); /* the wheels already turn: nothing to write */
    }
    xSemaphoreGive(s_lock);
    return same ? ESP_OK : ESP_ERR_INVALID_STATE;
}

esp_err_t motors_set_wheel(motor_id_t wheel, int speed, uint32_t duration_ms)
{
    ESP_RETURN_ON_FALSE(wheel < MOTOR_COUNT, ESP_ERR_INVALID_ARG, TAG, "bad wheel");
    int speeds[MOTOR_COUNT] = { 0 };
    speeds[wheel] = speed;
    return apply(speeds, duration_ms);
}

esp_err_t motors_stop(void)
{
    ESP_RETURN_ON_FALSE(motors_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    static const int stopped[MOTOR_COUNT] = { 0 };
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = apply_locked(stopped, 0);
    xSemaphoreGive(s_lock);
    return err;
}

void motors_get_speeds(int speeds[MOTOR_COUNT])
{
    for (int i = 0; i < MOTOR_COUNT; i++) {
        speeds[i] = 0;
    }
    if (!motors_ready()) {
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    for (int i = 0; i < MOTOR_COUNT; i++) {
        speeds[i] = s_speeds[i];
    }
    xSemaphoreGive(s_lock);
}
