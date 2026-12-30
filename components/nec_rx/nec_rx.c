#include "nec_rx.h"

#include <stdlib.h>

#include "driver/rmt_rx.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "nec_rx";

#define RESOLUTION_HZ       1000000     /* RMT counts in 1 us ticks */
#define BUFFER_SYMBOLS      64          /* one RMT memory block; a frame needs 34 */
#define GLITCH_NS           1250        /* shorter pulses are noise (max ~3 us on ESP32) */
#define FRAME_END_NS        12000000    /* line idle this long = end of frame (> 9 ms leader) */

/*
 * NEC timings in us. One RMT symbol = a burst (duration0) and the gap after it (duration1).
 * The receiver module reports the end of a burst late (measured: bursts ~190 us longer, gaps
 * as much shorter), so a symbol is judged by its period, burst + gap, which the remote's clock
 * keeps exact. The burst alone is only checked loosely.
 */
#define LEADER_BURST_US     9000
#define FRAME_PERIOD_US     (9000 + 4500)   /* leader of a full frame */
#define REPEAT_PERIOD_US    (9000 + 2250)   /* leader of a repeat code */
#define BIT0_PERIOD_US      (560 + 560)
#define BIT1_PERIOD_US      (560 + 1690)
#define TOLERANCE_PERCENT   25
#define BIT_BURST_MAX_US    1200            /* > nominal + stretching, < a 1-bit period */

#define FRAME_SYMBOLS       34          /* leader + 32 bits + end burst */
#define REPEAT_SYMBOLS      2           /* leader (9 + 2.25 ms) + end burst */
#define REPEAT_WINDOW_US    250000      /* a repeat must follow the last frame/repeat within this */

#define TASK_STACK          4096    /* the callback runs on it too, down to the I2C driver */
#define TASK_PRIORITY       5

typedef struct {
    rmt_channel_handle_t channel;
    QueueHandle_t done;                 /* RMT "frame received" events, ISR -> task */
    nec_rx_callback_t callback;
    void *ctx;
} nec_rx_t;

static bool near(uint32_t measured_us, uint32_t expected_us)
{
    uint32_t margin = expected_us * TOLERANCE_PERCENT / 100;
    return measured_us + margin >= expected_us && measured_us <= expected_us + margin;
}

static uint32_t period(const rmt_symbol_word_t *s)
{
    return s->duration0 + s->duration1;
}

/* Is this symbol a leader (9 ms burst) with the given period? */
static bool is_leader(const rmt_symbol_word_t *s, uint32_t period_us)
{
    return near(s->duration0, LEADER_BURST_US) && near(period(s), period_us);
}

/* One bit: a short burst, then a short (0) or long (1) gap. Returns 0, 1, or -1 if neither. */
static int decode_bit(const rmt_symbol_word_t *s)
{
    if (s->duration0 > BIT_BURST_MAX_US) {
        return -1;
    }
    if (near(period(s), BIT0_PERIOD_US)) {
        return 0;
    }
    if (near(period(s), BIT1_PERIOD_US)) {
        return 1;
    }
    return -1;
}

/* Full frame -> address and command. False if malformed or the command check fails. */
static bool decode_frame(const rmt_symbol_word_t *s, uint16_t *address, uint8_t *command)
{
    if (!is_leader(&s[0], FRAME_PERIOD_US)) {
        return false;
    }
    uint32_t bits = 0;
    for (int i = 0; i < 32; i++) {
        int bit = decode_bit(&s[1 + i]);
        if (bit < 0) {
            return false;
        }
        bits |= (uint32_t)bit << i; /* NEC sends the least significant bit first */
    }

    uint8_t addr = bits & 0xFF;
    uint8_t addr_inv = (bits >> 8) & 0xFF;
    uint8_t cmd = (bits >> 16) & 0xFF;
    uint8_t cmd_inv = (bits >> 24) & 0xFF;
    if ((uint8_t)~cmd != cmd_inv) {
        return false; /* transmission error */
    }
    /* Standard NEC sends ~address as a check; "extended NEC" uses those 8 bits for a 16-bit address. */
    *address = ((uint8_t)~addr == addr_inv) ? addr : (uint16_t)(bits & 0xFFFF);
    *command = cmd;
    return true;
}

static bool is_repeat(const rmt_symbol_word_t *s)
{
    return is_leader(&s[0], REPEAT_PERIOD_US);
}

/* Runs in interrupt context when the line has been idle for FRAME_END_NS: hand over to the task. */
static bool on_receive_done(rmt_channel_handle_t channel, const rmt_rx_done_event_data_t *edata, void *user_data)
{
    nec_rx_t *rx = user_data;
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(rx->done, edata, &woken);
    return woken == pdTRUE;
}

static void receive_task(void *arg)
{
    nec_rx_t *rx = arg;
    static rmt_symbol_word_t symbols[BUFFER_SYMBOLS]; /* RMT copies received symbols here */
    const rmt_receive_config_t receive_config = {
        .signal_range_min_ns = GLITCH_NS,
        .signal_range_max_ns = FRAME_END_NS,
    };
    nec_rx_event_t last = { 0 };
    int64_t last_us = 0;
    bool have_last = false;

    for (;;) {
        /* Arm the receiver for one frame; it fills `symbols` on its own and then signals `done`. */
        if (rmt_receive(rx->channel, symbols, sizeof(symbols), &receive_config) != ESP_OK) {
            ESP_LOGE(TAG, "rmt_receive failed");
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        rmt_rx_done_event_data_t done;
        xQueueReceive(rx->done, &done, portMAX_DELAY);

        int64_t now_us = esp_timer_get_time();
        nec_rx_event_t event;
        if (done.num_symbols >= FRAME_SYMBOLS - 1 &&
            decode_frame(done.received_symbols, &event.address, &event.command)) {
            event.repeat = false;
        } else if (done.num_symbols == REPEAT_SYMBOLS && is_repeat(done.received_symbols) &&
                   have_last && now_us - last_us < REPEAT_WINDOW_US) {
            event = last;
            event.repeat = true;
        } else {
            ESP_LOGD(TAG, "ignored %u symbols (noise or another protocol)", (unsigned)done.num_symbols);
            continue;
        }
        last = event;
        last_us = now_us;
        have_last = true;
        rx->callback(&event, rx->ctx);
    }
}

esp_err_t nec_rx_start(const nec_rx_config_t *config)
{
    ESP_RETURN_ON_FALSE(config && config->callback, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    nec_rx_t *rx = calloc(1, sizeof(*rx));
    ESP_RETURN_ON_FALSE(rx, ESP_ERR_NO_MEM, TAG, "no memory");
    rx->callback = config->callback;
    rx->ctx = config->ctx;
    rx->done = xQueueCreate(1, sizeof(rmt_rx_done_event_data_t));
    ESP_RETURN_ON_FALSE(rx->done, ESP_ERR_NO_MEM, TAG, "no memory");

    /* Allocated once at boot and never freed: a failure here leaves the receiver unavailable. */
    const rmt_rx_channel_config_t channel_config = {
        .gpio_num = config->gpio,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = RESOLUTION_HZ,
        .mem_block_symbols = BUFFER_SYMBOLS,
    };
    ESP_RETURN_ON_ERROR(rmt_new_rx_channel(&channel_config, &rx->channel), TAG, "RMT RX channel");
    const rmt_rx_event_callbacks_t callbacks = { .on_recv_done = on_receive_done };
    ESP_RETURN_ON_ERROR(rmt_rx_register_event_callbacks(rx->channel, &callbacks, rx), TAG, "callback");
    ESP_RETURN_ON_ERROR(rmt_enable(rx->channel), TAG, "enable");

    ESP_RETURN_ON_FALSE(xTaskCreate(receive_task, "nec_rx", TASK_STACK, rx, TASK_PRIORITY, NULL) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "task");
    return ESP_OK;
}
