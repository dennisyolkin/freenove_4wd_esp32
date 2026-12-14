#include "hardware/ir_remote.h"

#include <stddef.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "nec_rx.h"

#include "board.h"

static const char *TAG = "ir_remote";

/*
 * The kit's 21-key remote, named after the labels printed on the buttons (address 0x00).
 * NEC sends bits LSB first; the vendor tutorial lists codes read MSB first, e.g. "+" = 0xFF02FD:
 * its byte 0x02 = 00000010 read backwards is 01000000 = 0x40.
 */
typedef struct {
    uint8_t command;
    const char *name;
} key_name_t;

static const key_name_t KEYS[] = {
    { 0x45, "power" }, { 0x47, "menu" },
    { 0x44, "test" },  { 0x40, "plus" },  { 0x43, "back" },
    { 0x07, "prev" },  { 0x15, "play" },  { 0x09, "next" },
    { 0x16, "0" },     { 0x19, "minus" }, { 0x0D, "c" },
    { 0x0C, "1" },     { 0x18, "2" },     { 0x5E, "3" },
    { 0x08, "4" },     { 0x1C, "5" },     { 0x5A, "6" },
    { 0x42, "7" },     { 0x52, "8" },     { 0x4A, "9" },
};

static bool s_ready;
static portMUX_TYPE s_spinlock = portMUX_INITIALIZER_UNLOCKED; /* guards the fields below */
static bool s_have_last;
static uint16_t s_address;      /* last key press */
static uint8_t s_command;
static uint32_t s_repeats;      /* repeat codes since that press */
static int64_t s_last_us;       /* time of the last signal (press or repeat) */
static uint32_t s_presses;

static const char *key_name(uint16_t address, uint8_t command)
{
    if (address != BOARD_IR_REMOTE_ADDRESS) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(KEYS) / sizeof(KEYS[0]); i++) {
        if (KEYS[i].command == command) {
            return KEYS[i].name;
        }
    }
    return NULL;
}

/* Called from the receiver's task for every frame and repeat code. */
static void on_key(const nec_rx_event_t *event, void *ctx)
{
    taskENTER_CRITICAL(&s_spinlock);
    if (event->repeat) {
        s_repeats++; /* nec_rx only reports a repeat right after a press of the same key */
    } else {
        s_address = event->address;
        s_command = event->command;
        s_repeats = 0;
        s_presses++;
    }
    s_last_us = esp_timer_get_time();
    s_have_last = true;
    taskEXIT_CRITICAL(&s_spinlock);

    if (!event->repeat) {
        const char *name = key_name(event->address, event->command);
        ESP_LOGI(TAG, "Key %s (address 0x%02X, command 0x%02X)", name ? name : "?", event->address, event->command);
    }
}

esp_err_t ir_remote_init(void)
{
    const nec_rx_config_t config = { .gpio = BOARD_IR_GPIO, .callback = on_key };
    ESP_RETURN_ON_ERROR(nec_rx_start(&config), TAG, "NEC receiver");
    s_ready = true;
    ESP_LOGI(TAG, "Ready (GPIO%d)", BOARD_IR_GPIO);
    return ESP_OK;
}

bool ir_remote_ready(void)
{
    return s_ready;
}

bool ir_remote_last(ir_remote_key_t *key, uint32_t *presses)
{
    taskENTER_CRITICAL(&s_spinlock);
    bool have = s_have_last;
    uint16_t address = s_address;
    uint8_t command = s_command;
    uint32_t repeats = s_repeats;
    int64_t last_us = s_last_us;
    uint32_t count = s_presses;
    taskEXIT_CRITICAL(&s_spinlock);

    if (presses) {
        *presses = count;
    }
    if (!have) {
        return false;
    }
    key->address = address;
    key->command = command;
    key->key = key_name(address, command);
    key->repeats = repeats;
    key->age_ms = (uint32_t)((esp_timer_get_time() - last_us) / 1000);
    return true;
}
