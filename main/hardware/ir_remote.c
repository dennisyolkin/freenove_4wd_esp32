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
} key_info_t;

static const key_info_t KEYS[IR_KEY_COUNT] = {
    [IR_KEY_POWER] = { 0x45, "power" }, [IR_KEY_MENU]  = { 0x47, "menu" },
    [IR_KEY_TEST]  = { 0x44, "test" },  [IR_KEY_PLUS]  = { 0x40, "plus" },  [IR_KEY_BACK] = { 0x43, "back" },
    [IR_KEY_PREV]  = { 0x07, "prev" },  [IR_KEY_PLAY]  = { 0x15, "play" },  [IR_KEY_NEXT] = { 0x09, "next" },
    [IR_KEY_0]     = { 0x16, "0" },     [IR_KEY_MINUS] = { 0x19, "minus" }, [IR_KEY_C]    = { 0x0D, "c" },
    [IR_KEY_1]     = { 0x0C, "1" },     [IR_KEY_2]     = { 0x18, "2" },     [IR_KEY_3]    = { 0x5E, "3" },
    [IR_KEY_4]     = { 0x08, "4" },     [IR_KEY_5]     = { 0x1C, "5" },     [IR_KEY_6]    = { 0x5A, "6" },
    [IR_KEY_7]     = { 0x42, "7" },     [IR_KEY_8]     = { 0x52, "8" },     [IR_KEY_9]    = { 0x4A, "9" },
};

static bool s_ready;
static volatile ir_remote_callback_t s_callback; /* NULL: nobody is interested */
static portMUX_TYPE s_spinlock = portMUX_INITIALIZER_UNLOCKED; /* guards the fields below */
static bool s_have_last;
static uint16_t s_address;      /* last key press */
static uint8_t s_command;
static uint32_t s_repeats;      /* repeat codes since that press */
static int64_t s_last_us;       /* time of the last signal (press or repeat) */
static uint32_t s_presses;

/* Which button sends this? False for unknown codes and other remotes. */
static bool find_key(uint16_t address, uint8_t command, ir_key_t *key)
{
    if (address != BOARD_IR_REMOTE_ADDRESS) {
        return false;
    }
    for (int i = 0; i < IR_KEY_COUNT; i++) {
        if (KEYS[i].command == command) {
            *key = i;
            return true;
        }
    }
    return false;
}

/* Called from the receiver's task for every frame and repeat code. */
static void on_signal(const nec_rx_event_t *event, void *ctx)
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

    ir_key_t key;
    bool known = find_key(event->address, event->command, &key);
    if (!event->repeat) {
        ESP_LOGI(TAG, "Key %s (address 0x%02X, command 0x%02X)", known ? KEYS[key].name : "?",
                 event->address, event->command);
    }
    ir_remote_callback_t callback = s_callback;
    if (known && callback) {
        callback(key, event->repeat);
    }
}

esp_err_t ir_remote_init(void)
{
    const nec_rx_config_t config = { .gpio = BOARD_IR_GPIO, .callback = on_signal };
    ESP_RETURN_ON_ERROR(nec_rx_start(&config), TAG, "NEC receiver");
    s_ready = true;
    ESP_LOGI(TAG, "Ready (GPIO%d)", BOARD_IR_GPIO);
    return ESP_OK;
}

bool ir_remote_ready(void)
{
    return s_ready;
}

void ir_remote_on_key(ir_remote_callback_t callback)
{
    s_callback = callback;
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
    ir_key_t id;
    key->key = find_key(address, command, &id) ? KEYS[id].name : NULL;
    key->repeats = repeats;
    key->age_ms = (uint32_t)((esp_timer_get_time() - last_us) / 1000);
    return true;
}
