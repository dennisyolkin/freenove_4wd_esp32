#include "hardware/servos.h"

#include <stdint.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "board.h"

static const char *TAG = "servos";

typedef struct {
    const char *name;
    uint8_t channel;    /* PCA9685 channel */
    int min_deg;        /* mechanical/safe limits */
    int max_deg;
    int8_t direction;   /* +1, or -1 for a servo that turns the other way */
} servo_hw_t;

static const servo_hw_t SERVOS[SERVO_COUNT] = {
    [SERVO_PAN]  = { "pan",  BOARD_SERVO_PAN_CHANNEL,  BOARD_SERVO_PAN_MIN_DEG,  BOARD_SERVO_PAN_MAX_DEG,
                     BOARD_SERVO_PAN_DIRECTION },
    [SERVO_TILT] = { "tilt", BOARD_SERVO_TILT_CHANNEL, BOARD_SERVO_TILT_MIN_DEG, BOARD_SERVO_TILT_MAX_DEG,
                     BOARD_SERVO_TILT_DIRECTION },
};

static pca9685_handle_t s_pwm;
static SemaphoreHandle_t s_lock;    /* guards s_angles and keeps angle + PCA9685 write consistent */
static int s_angles[SERVO_COUNT];

/* Linear map: 0 deg -> 500 us, 180 deg -> 2500 us (the standard hobby-servo range). */
static uint32_t angle_to_pulse_us(int angle_deg)
{
    const int span_us = BOARD_SERVO_PULSE_180_DEG_US - BOARD_SERVO_PULSE_0_DEG_US;
    return BOARD_SERVO_PULSE_0_DEG_US + (span_us * angle_deg + 90) / 180;
}

static esp_err_t set_locked(servo_id_t id, int angle_deg)
{
    /* Mirrored around the centre, so 90 deg is the same position in both directions. */
    int shaft_deg = SERVOS[id].direction < 0 ? 180 - angle_deg : angle_deg;
    esp_err_t err = pca9685_set_pulse_us(s_pwm, SERVOS[id].channel, angle_to_pulse_us(shaft_deg));
    if (err == ESP_OK) {
        s_angles[id] = angle_deg;
    }
    return err;
}

esp_err_t servos_init(pca9685_handle_t pwm)
{
    ESP_RETURN_ON_FALSE(pwm, ESP_ERR_INVALID_ARG, TAG, "pwm is NULL");
    ESP_RETURN_ON_FALSE(!s_pwm, ESP_ERR_INVALID_STATE, TAG, "already initialised");

    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "no memory for mutex");
    s_pwm = pwm;

    /* Move to a known position: the head was assembled with both servos at 90 deg. */
    esp_err_t result = ESP_OK;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    for (int i = 0; i < SERVO_COUNT; i++) {
        esp_err_t err = set_locked(i, BOARD_SERVO_HOME_DEG);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "%s: %s", SERVOS[i].name, esp_err_to_name(err));
            result = err;
        }
    }
    xSemaphoreGive(s_lock);

    ESP_LOGI(TAG, "Ready, centred at %d deg", BOARD_SERVO_HOME_DEG);
    return result;
}

bool servos_ready(void)
{
    return s_pwm != NULL;
}

esp_err_t servos_set(servo_id_t servo, int angle_deg)
{
    ESP_RETURN_ON_FALSE(servos_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_FALSE(servo < SERVO_COUNT, ESP_ERR_INVALID_ARG, TAG, "bad servo");
    const servo_hw_t *hw = &SERVOS[servo];
    ESP_RETURN_ON_FALSE(angle_deg >= hw->min_deg && angle_deg <= hw->max_deg, ESP_ERR_INVALID_ARG,
                        TAG, "%s: %d deg outside %d..%d", hw->name, angle_deg, hw->min_deg, hw->max_deg);

    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = set_locked(servo, angle_deg);
    xSemaphoreGive(s_lock);
    return err;
}

void servos_get_info(servo_id_t servo, servo_info_t *info)
{
    const servo_hw_t *hw = &SERVOS[servo];
    info->name = hw->name;
    info->min_deg = hw->min_deg;
    info->max_deg = hw->max_deg;
    info->angle_deg = BOARD_SERVO_HOME_DEG;
    if (servos_ready()) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        info->angle_deg = s_angles[servo];
        xSemaphoreGive(s_lock);
    }
}

bool servos_find(const char *name, servo_id_t *servo)
{
    for (int i = 0; i < SERVO_COUNT; i++) {
        if (name && strcmp(name, SERVOS[i].name) == 0) {
            *servo = i;
            return true;
        }
    }
    return false;
}
