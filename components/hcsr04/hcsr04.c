#include "hcsr04.h"

#include <stdlib.h>

#include "driver/gpio.h"
#include "driver/mcpwm_cap.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

static const char *TAG = "hcsr04";

#define TRIG_PULSE_US   10      /* the module needs a Trig pulse of at least 10 us */

struct hcsr04 {
    int trig_gpio;
    uint32_t timeout_ms;
    mcpwm_cap_timer_handle_t cap_timer;     /* free-running counter the edges are stamped with */
    mcpwm_cap_channel_handle_t cap_chan;    /* watches the Echo pin */
    uint32_t ticks_per_us;                  /* capture counter resolution (80 at 80 MHz) */
    uint32_t rise_ticks;                    /* timestamp of the last rising edge (ISR only) */
    QueueHandle_t result;                   /* 1-slot queue: pulse length in ticks, ISR -> task */
    SemaphoreHandle_t lock;                 /* one measurement at a time */
};

/*
 * Runs in interrupt context on every Echo edge, with the hardware timestamp of that edge.
 * Keep it short: remember the rising edge, and on the falling edge hand the difference to the task.
 */
static bool on_capture(mcpwm_cap_channel_handle_t chan, const mcpwm_capture_event_data_t *edata,
                       void *user_data)
{
    struct hcsr04 *dev = user_data;
    if (edata->cap_edge == MCPWM_CAP_EDGE_POS) {
        dev->rise_ticks = edata->cap_value;
        return false;
    }
    /* Unsigned subtraction stays correct when the 32-bit counter wraps around (every ~53 s). */
    uint32_t pulse_ticks = edata->cap_value - dev->rise_ticks;
    BaseType_t woken = pdFALSE;
    xQueueOverwriteFromISR(dev->result, &pulse_ticks, &woken);
    return woken == pdTRUE; /* ask for a context switch if the waiting task should run now */
}

static esp_err_t setup_capture(struct hcsr04 *dev, int echo_gpio)
{
    const mcpwm_capture_timer_config_t timer_config = {
        .group_id = 0,
        .clk_src = MCPWM_CAPTURE_CLK_SRC_DEFAULT,
    };
    ESP_RETURN_ON_ERROR(mcpwm_new_capture_timer(&timer_config, &dev->cap_timer), TAG, "capture timer");

    uint32_t resolution_hz;
    ESP_RETURN_ON_ERROR(mcpwm_capture_timer_get_resolution(dev->cap_timer, &resolution_hz), TAG, "resolution");
    dev->ticks_per_us = resolution_hz / 1000000;

    const mcpwm_capture_channel_config_t chan_config = {
        .gpio_num = echo_gpio,
        .prescale = 1,
        .flags.pos_edge = true,     /* Echo rises: sound sent */
        .flags.neg_edge = true,     /* Echo falls: echo received */
    };
    ESP_RETURN_ON_ERROR(mcpwm_new_capture_channel(dev->cap_timer, &chan_config, &dev->cap_chan), TAG,
                        "capture channel");
    /* Echo idles low; the pull-down keeps it low (no edges) if the sensor is unplugged. */
    ESP_RETURN_ON_ERROR(gpio_set_pull_mode(echo_gpio, GPIO_PULLDOWN_ONLY), TAG, "echo pull-down");

    const mcpwm_capture_event_callbacks_t callbacks = { .on_cap = on_capture };
    ESP_RETURN_ON_ERROR(mcpwm_capture_channel_register_event_callbacks(dev->cap_chan, &callbacks, dev), TAG,
                        "callback");
    ESP_RETURN_ON_ERROR(mcpwm_capture_channel_enable(dev->cap_chan), TAG, "enable channel");
    ESP_RETURN_ON_ERROR(mcpwm_capture_timer_enable(dev->cap_timer), TAG, "enable timer");
    ESP_RETURN_ON_ERROR(mcpwm_capture_timer_start(dev->cap_timer), TAG, "start timer");
    return ESP_OK;
}

esp_err_t hcsr04_create(const hcsr04_config_t *config, hcsr04_handle_t *out)
{
    ESP_RETURN_ON_FALSE(config && out && config->timeout_ms > 0, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    struct hcsr04 *dev = calloc(1, sizeof(*dev));
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_NO_MEM, TAG, "no memory");
    dev->trig_gpio = config->trig_gpio;
    dev->timeout_ms = config->timeout_ms;
    dev->result = xQueueCreate(1, sizeof(uint32_t));
    dev->lock = xSemaphoreCreateMutex();
    if (!dev->result || !dev->lock) {
        ESP_LOGE(TAG, "no memory");
        goto fail;
    }

    /* Trig: plain output, idle low. */
    const gpio_config_t trig_config = {
        .pin_bit_mask = 1ULL << config->trig_gpio,
        .mode = GPIO_MODE_OUTPUT,
    };
    if (gpio_config(&trig_config) != ESP_OK || gpio_set_level(config->trig_gpio, 0) != ESP_OK) {
        ESP_LOGE(TAG, "trig GPIO%d", config->trig_gpio);
        goto fail;
    }
    if (setup_capture(dev, config->echo_gpio) != ESP_OK) {
        goto fail;
    }

    *out = dev;
    return ESP_OK;

fail:
    /* Resources created so far are kept: a failed init happens once at boot, and the module is
     * then reported as unavailable. Only the memory is freed if nothing else was set up. */
    if (!dev->cap_timer) {
        if (dev->result) {
            vQueueDelete(dev->result);
        }
        if (dev->lock) {
            vSemaphoreDelete(dev->lock);
        }
        free(dev);
    }
    return ESP_FAIL;
}

esp_err_t hcsr04_measure(hcsr04_handle_t dev, uint32_t *echo_us)
{
    ESP_RETURN_ON_FALSE(dev && echo_us, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    xSemaphoreTake(dev->lock, portMAX_DELAY);
    xQueueReset(dev->result); /* drop a result from an earlier, timed-out measurement */

    gpio_set_level(dev->trig_gpio, 1);
    esp_rom_delay_us(TRIG_PULSE_US);
    gpio_set_level(dev->trig_gpio, 0);

    uint32_t pulse_ticks;
    esp_err_t err = ESP_ERR_TIMEOUT;
    if (xQueueReceive(dev->result, &pulse_ticks, pdMS_TO_TICKS(dev->timeout_ms)) == pdTRUE) {
        *echo_us = pulse_ticks / dev->ticks_per_us;
        err = ESP_OK;
    }
    xSemaphoreGive(dev->lock);
    return err;
}
