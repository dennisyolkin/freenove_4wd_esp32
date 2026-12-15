#include "ws2812.h"

#include <stdlib.h>

#include "driver/gpio.h"
#include "driver/rmt_tx.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"

static const char *TAG = "ws2812";

#define RESOLUTION_HZ   10000000    /* RMT ticks of 0.1 us */
/* WS2812B datasheet: each time +-150 ns, 1.25 us per bit. */
#define T0H_TICKS       4           /* bit 0: 0.4 us high */
#define T0L_TICKS       8           /*        0.8 us low */
#define T1H_TICKS       8           /* bit 1: 0.8 us high */
#define T1L_TICKS       4           /*        0.4 us low */
#define LATCH_US        300         /* low time that makes the LEDs show the new colours (> 280 us) */
/*
 * RMT memory comes in blocks of 64 symbols (8 blocks on the ESP32). If a whole frame (24 symbols
 * per LED + an end marker) fits, it is written before sending starts; otherwise an interrupt has
 * to refill the memory while sending, and a late refill corrupts the frame.
 */
#define MEM_BLOCK       64
#define MEM_MAX         (6 * MEM_BLOCK)  /* leave two blocks to other RMT channels (IR receiver) */
#define QUEUE_DEPTH     4
#define SEND_TIMEOUT_MS 100

struct ws2812 {
    int gpio;
    size_t led_count;
    rmt_channel_handle_t channel;
    rmt_encoder_handle_t encoder;
    uint8_t *wire;                  /* led_count * 3 bytes in wire order (GRB) */
};

esp_err_t ws2812_create(const ws2812_config_t *config, ws2812_handle_t *out)
{
    ESP_RETURN_ON_FALSE(config && out && config->led_count > 0, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    struct ws2812 *dev = calloc(1, sizeof(*dev));
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_NO_MEM, TAG, "no memory");
    dev->gpio = config->gpio;
    dev->led_count = config->led_count;
    dev->wire = calloc(config->led_count, 3);
    ESP_RETURN_ON_FALSE(dev->wire, ESP_ERR_NO_MEM, TAG, "no memory");

    size_t frame_symbols = config->led_count * 24 + 1;
    size_t mem_symbols = (frame_symbols + MEM_BLOCK - 1) / MEM_BLOCK * MEM_BLOCK;
    if (mem_symbols > MEM_MAX) {
        mem_symbols = MEM_MAX;
        ESP_LOGW(TAG, "%u LEDs don't fit in RMT memory: refilled while sending", (unsigned)config->led_count);
    }

    /* Allocated once at boot and never freed: a failure here leaves the LEDs unavailable. */
    const rmt_tx_channel_config_t channel_config = {
        .gpio_num = config->gpio,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = RESOLUTION_HZ,
        .mem_block_symbols = mem_symbols,
        .trans_queue_depth = QUEUE_DEPTH,
    };
    ESP_RETURN_ON_ERROR(rmt_new_tx_channel(&channel_config, &dev->channel), TAG, "RMT TX channel");

    /* The bytes encoder turns every bit of the payload into one of these two RMT symbols. */
    const rmt_bytes_encoder_config_t encoder_config = {
        .bit0 = { .level0 = 1, .duration0 = T0H_TICKS, .level1 = 0, .duration1 = T0L_TICKS },
        .bit1 = { .level0 = 1, .duration0 = T1H_TICKS, .level1 = 0, .duration1 = T1L_TICKS },
        .flags.msb_first = 1,
    };
    ESP_RETURN_ON_ERROR(rmt_new_bytes_encoder(&encoder_config, &dev->encoder), TAG, "encoder");
    ESP_RETURN_ON_ERROR(rmt_enable(dev->channel), TAG, "enable");

    *out = dev;
    return ESP_OK;
}

esp_err_t ws2812_write(ws2812_handle_t dev, const uint8_t (*rgb)[3])
{
    ESP_RETURN_ON_FALSE(dev && rgb, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    for (size_t i = 0; i < dev->led_count; i++) {
        dev->wire[3 * i + 0] = rgb[i][1]; /* WS2812 expects green, red, blue */
        dev->wire[3 * i + 1] = rgb[i][0];
        dev->wire[3 * i + 2] = rgb[i][2];
    }
    const rmt_transmit_config_t transmit_config = { .loop_count = 0, .flags.eot_level = 0 };
    ESP_RETURN_ON_ERROR(rmt_transmit(dev->channel, dev->encoder, dev->wire, dev->led_count * 3, &transmit_config),
                        TAG, "transmit");
    ESP_RETURN_ON_ERROR(rmt_tx_wait_all_done(dev->channel, SEND_TIMEOUT_MS), TAG, "wait");
    /* The line idles low after the last bit; keep it so long enough for the LEDs to latch. */
    esp_rom_delay_us(LATCH_US);
    return ESP_OK;
}

esp_err_t ws2812_release_pin(ws2812_handle_t dev)
{
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_INVALID_ARG, TAG, "invalid argument");
    ESP_RETURN_ON_ERROR(rmt_disable(dev->channel), TAG, "disable");
    /* Stop driving the pad: it floats to whatever the rest of the circuit sets. */
    ESP_RETURN_ON_ERROR(gpio_output_disable(dev->gpio), TAG, "output disable");
    return ESP_OK;
}

esp_err_t ws2812_restore_pin(ws2812_handle_t dev)
{
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_INVALID_ARG, TAG, "invalid argument");
    /* Reconnect the RMT output signal to the pad (the channel must be disabled for this). */
    ESP_RETURN_ON_ERROR(rmt_tx_switch_gpio(dev->channel, dev->gpio, false), TAG, "reconnect");
    ESP_RETURN_ON_ERROR(rmt_enable(dev->channel), TAG, "enable");
    /*
     * While released, the line may have looked like data bits to the first LED. Hold it low for
     * the latch time, so those bits end as a frame of their own instead of shifting the next one.
     */
    esp_rom_delay_us(LATCH_US);
    return ESP_OK;
}
