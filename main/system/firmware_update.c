#include "system/firmware_update.h"

#include <stdint.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "hardware/buzzer.h"
#include "hardware/camera.h"
#include "hardware/motors.h"

static const char *TAG = "firmware";

#define PROBATION_TASK_STACK    4096
#define PROBATION_TASK_PRIORITY 2
#define CAMERA_RETRY_MS         1000

static TaskHandle_t s_probation_task; /* NULL unless on probation */
static volatile bool s_confirmed = true;
static volatile bool s_updating;
static esp_ota_handle_t s_ota;

/* Saving the decision erases a sector of flash, so the camera must be off (see camera_pause()). */
static void pause_camera(void)
{
    while (camera_pause() != ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(CAMERA_RETRY_MS));
    }
}

/*
 * Exists only during probation: waits for firmware_confirm() or the timeout, whichever is first.
 * One task takes both decisions, so they can't collide, and no caller has to wait for the flash.
 */
static void probation_task(void *arg)
{
    const TickType_t timeout = pdMS_TO_TICKS(FIRMWARE_CONFIRM_TIMEOUT_MIN * 60 * 1000);
    const bool works = ulTaskNotifyTake(pdTRUE, timeout) > 0;

    if (!works) {
        ESP_LOGE(TAG, "Nobody reached this version within %d min: going back", FIRMWARE_CONFIRM_TIMEOUT_MIN);
        motors_stop();
    }
    pause_camera();
    esp_err_t err = works ? esp_ota_mark_app_valid_cancel_rollback()
                          : esp_ota_mark_app_invalid_rollback_and_reboot(); /* returns only on failure */
    camera_resume();
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "New version confirmed");
        s_confirmed = true;
    } else {
        ESP_LOGE(TAG, "Could not %s this version: %s", works ? "confirm" : "leave", esp_err_to_name(err));
    }
    vTaskDelete(NULL);
}

esp_err_t firmware_update_init(void)
{
    /* Images flashed over USB have no such state: they need no confirmation. */
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK ||
        state != ESP_OTA_IMG_PENDING_VERIFY) {
        return ESP_OK;
    }
    ESP_LOGW(TAG, "First run of a new version: it must be reached within %d min", FIRMWARE_CONFIRM_TIMEOUT_MIN);
    s_confirmed = false;
    ESP_RETURN_ON_FALSE(xTaskCreate(probation_task, "probation", PROBATION_TASK_STACK, NULL,
                                    PROBATION_TASK_PRIORITY, &s_probation_task) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "probation task");
    return ESP_OK;
}

bool firmware_confirmed(void)
{
    return s_confirmed;
}

void firmware_confirm(void)
{
    /* Taking the handle makes sure that the task, which deletes itself, is notified only once. */
    TaskHandle_t task = s_probation_task;
    if (task) {
        s_probation_task = NULL;
        xTaskNotifyGive(task);
    }
}

/* An image starts with these three, one after the other. */
typedef struct {
    esp_image_header_t image;
    esp_image_segment_header_t segment;
    esp_app_desc_t app;
} image_start_t;
_Static_assert(sizeof(image_start_t) == FIRMWARE_HEADER_LEN, "FIRMWARE_HEADER_LEN is wrong");

const char *firmware_check_header(const void *data, size_t len)
{
    image_start_t start;
    if (len < sizeof(start)) {
        return "not a firmware image";
    }
    memcpy(&start, data, sizeof(start)); /* `data` may be unaligned */
    if (start.image.magic != ESP_IMAGE_HEADER_MAGIC || start.app.magic_word != ESP_APP_DESC_MAGIC_WORD) {
        return "not a firmware image";
    }
    if (start.image.chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID) {
        return "firmware for another chip";
    }
    const esp_app_desc_t *running = esp_app_get_description();
    if (strncmp(start.app.project_name, running->project_name, sizeof(running->project_name)) != 0) {
        return "firmware of another project";
    }
    return NULL;
}

size_t firmware_max_size(void)
{
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    return slot ? slot->size : 0;
}

esp_err_t firmware_begin(void)
{
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    ESP_RETURN_ON_FALSE(slot, ESP_ERR_NOT_FOUND, TAG, "no free app slot");

    s_updating = true; /* before stopping: nothing may start the wheels again */
    motors_stop();
    buzzer_stop();
    esp_err_t err = camera_pause();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Camera busy");
        s_updating = false;
        return err;
    }
    /* Sequential: each 4 KB is erased just before it is written, instead of 1.9 MB up front. */
    err = esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &s_ota);
    if (err != ESP_OK) {
        camera_resume();
        s_updating = false;
        return err;
    }
    ESP_LOGI(TAG, "Writing a new version to %s", slot->label);
    return ESP_OK;
}

bool firmware_updating(void)
{
    return s_updating;
}

esp_err_t firmware_write(const void *data, size_t len)
{
    return esp_ota_write(s_ota, data, len);
}

esp_err_t firmware_finish(void)
{
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    esp_err_t err = esp_ota_end(s_ota); /* checks the checksum and the signature */
    if (err == ESP_OK) {
        err = esp_ota_set_boot_partition(slot); /* and checks them again */
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "New version refused: %s", esp_err_to_name(err));
        camera_resume();
        s_updating = false;
    }
    return err;
}

void firmware_abort(void)
{
    esp_ota_abort(s_ota);
    camera_resume();
    s_updating = false;
}
