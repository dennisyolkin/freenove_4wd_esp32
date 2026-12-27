#include "hardware/buzzer.h"

#include <string.h>

#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "board.h"

static const char *TAG = "buzzer";

#define LEDC_MODE           LEDC_LOW_SPEED_MODE
#define LEDC_RESOLUTION     LEDC_TIMER_10_BIT   /* duty 0..1024 */
#define DUTY_TONE           512                 /* 50 %: cleanest and loudest square wave */
#define DUTY_SILENT         0
#define INITIAL_FREQ_HZ     2000                /* any valid value; the buzzer is silent at start */

static bool s_ready;
static SemaphoreHandle_t s_lock;        /* guards the melody state and the LEDC writes */
static esp_timer_handle_t s_note_timer; /* one-shot: fires when the current note ends */
static buzzer_note_t s_notes[BUZZER_MAX_NOTES];
static size_t s_count;                  /* notes in the current melody (0 = nothing playing) */
static size_t s_index;                  /* note being played */
static int64_t s_note_end_us;           /* when the current note ends (esp_timer time) */

static esp_err_t set_tone(uint32_t freq_hz)
{
    if (freq_hz == 0) {
        ESP_RETURN_ON_ERROR(ledc_set_duty(LEDC_MODE, BOARD_BUZZER_LEDC_CHANNEL, DUTY_SILENT), TAG, "duty");
    } else {
        ESP_RETURN_ON_ERROR(ledc_set_freq(LEDC_MODE, BOARD_BUZZER_LEDC_TIMER, freq_hz), TAG, "freq");
        ESP_RETURN_ON_ERROR(ledc_set_duty(LEDC_MODE, BOARD_BUZZER_LEDC_CHANNEL, DUTY_TONE), TAG, "duty");
    }
    /* set_duty only stages the value; update_duty makes the hardware use it. */
    return ledc_update_duty(LEDC_MODE, BOARD_BUZZER_LEDC_CHANNEL);
}

/* (Re)start the timer that ends the current note. Caller holds s_lock. */
static void start_note_timer_locked(uint32_t duration_ms)
{
    esp_timer_stop(s_note_timer); /* fails harmlessly if the timer isn't running */
    s_note_end_us = esp_timer_get_time() + (int64_t)duration_ms * 1000;
    esp_timer_start_once(s_note_timer, (uint64_t)duration_ms * 1000);
}

/* Play note s_index, or go silent after the last one. Caller holds s_lock. */
static void play_current_locked(void)
{
    esp_timer_stop(s_note_timer); /* fails harmlessly if the timer isn't running */
    if (s_index >= s_count) {
        s_count = 0;
        set_tone(0);
        return;
    }
    const buzzer_note_t *note = &s_notes[s_index];
    if (set_tone(note->freq_hz) != ESP_OK) {
        s_count = 0;
        set_tone(0);
        return;
    }
    start_note_timer_locked(note->duration_ms);
}

/*
 * Runs in the esp_timer task when a note ends. If a new melody started while this callback
 * waited for the lock, the current note isn't over yet: ignore this stale expiry.
 */
static void on_note_timer(void *arg)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_count > 0 && esp_timer_get_time() >= s_note_end_us) {
        s_index++;
        play_current_locked();
    }
    xSemaphoreGive(s_lock);
}

esp_err_t buzzer_init(void)
{
    ESP_RETURN_ON_FALSE(!s_ready, ESP_ERR_INVALID_STATE, TAG, "already initialised");

    s_lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lock, ESP_ERR_NO_MEM, TAG, "no memory for mutex");

    const esp_timer_create_args_t timer_args = {
        .callback = on_note_timer,
        .name = "buzzer_note",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_note_timer), TAG, "create timer");

    const ledc_timer_config_t timer_config = {
        .speed_mode = LEDC_MODE,
        .timer_num = BOARD_BUZZER_LEDC_TIMER,
        .duty_resolution = LEDC_RESOLUTION,
        .freq_hz = INITIAL_FREQ_HZ,
        .clk_cfg = LEDC_USE_APB_CLK, /* 80 MHz: covers 50 Hz .. 10 kHz at 10-bit resolution */
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer_config), TAG, "LEDC timer");

    const ledc_channel_config_t channel_config = {
        .gpio_num = BOARD_BUZZER_GPIO,
        .speed_mode = LEDC_MODE,
        .channel = BOARD_BUZZER_LEDC_CHANNEL,
        .timer_sel = BOARD_BUZZER_LEDC_TIMER,
        .duty = DUTY_SILENT,
        .hpoint = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&channel_config), TAG, "LEDC channel");

    s_ready = true;
    ESP_LOGI(TAG, "Ready on GPIO%d", BOARD_BUZZER_GPIO);
    return ESP_OK;
}

bool buzzer_ready(void)
{
    return s_ready;
}

esp_err_t buzzer_play(const buzzer_note_t *notes, size_t count)
{
    ESP_RETURN_ON_FALSE(buzzer_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_FALSE(notes && count > 0 && count <= BUZZER_MAX_NOTES, ESP_ERR_INVALID_ARG, TAG,
                        "1..%d notes", BUZZER_MAX_NOTES);
    uint32_t total_ms = 0;
    for (size_t i = 0; i < count; i++) {
        uint32_t f = notes[i].freq_hz;
        uint32_t d = notes[i].duration_ms;
        ESP_RETURN_ON_FALSE(f == 0 || (f >= BUZZER_FREQ_MIN_HZ && f <= BUZZER_FREQ_MAX_HZ),
                            ESP_ERR_INVALID_ARG, TAG, "note %u: bad frequency", (unsigned)i);
        ESP_RETURN_ON_FALSE(d >= BUZZER_NOTE_MIN_MS && d <= BUZZER_NOTE_MAX_MS,
                            ESP_ERR_INVALID_ARG, TAG, "note %u: bad duration", (unsigned)i);
        total_ms += d;
    }
    ESP_RETURN_ON_FALSE(total_ms <= BUZZER_TOTAL_MAX_MS, ESP_ERR_INVALID_ARG, TAG, "melody too long");

    xSemaphoreTake(s_lock, portMAX_DELAY);
    memcpy(s_notes, notes, count * sizeof(notes[0]));
    s_count = count;
    s_index = 0;
    play_current_locked();
    xSemaphoreGive(s_lock);
    return ESP_OK;
}

esp_err_t buzzer_hold(uint16_t freq_hz, uint16_t duration_ms)
{
    ESP_RETURN_ON_FALSE(buzzer_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    ESP_RETURN_ON_FALSE(freq_hz >= BUZZER_FREQ_MIN_HZ && freq_hz <= BUZZER_FREQ_MAX_HZ,
                        ESP_ERR_INVALID_ARG, TAG, "bad frequency");
    ESP_RETURN_ON_FALSE(duration_ms >= BUZZER_NOTE_MIN_MS && duration_ms <= BUZZER_NOTE_MAX_MS,
                        ESP_ERR_INVALID_ARG, TAG, "bad duration");

    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_count == 1 && s_notes[0].freq_hz == freq_hz) {
        start_note_timer_locked(duration_ms); /* already sounding: leave the tone alone, no click */
    } else {
        s_notes[0] = (buzzer_note_t){ .freq_hz = freq_hz, .duration_ms = duration_ms };
        s_count = 1;
        s_index = 0;
        play_current_locked();
    }
    xSemaphoreGive(s_lock);
    return ESP_OK;
}

esp_err_t buzzer_stop(void)
{
    ESP_RETURN_ON_FALSE(buzzer_ready(), ESP_ERR_INVALID_STATE, TAG, "not initialised");
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_timer_stop(s_note_timer);
    s_count = 0;
    esp_err_t err = set_tone(0);
    xSemaphoreGive(s_lock);
    return err;
}

bool buzzer_playing(void)
{
    if (!buzzer_ready()) {
        return false;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool playing = s_count > 0;
    xSemaphoreGive(s_lock);
    return playing;
}
