#include "api/api_crash.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_check.h"
#include "esp_core_dump.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_private/panic_reason.h" /* PANIC_RSN_* */
#include "xtensa/config/core.h" /* XCHAL_EXCCAUSE_NUM */
#include "xtensa/corebits.h"    /* EXCCAUSE_* */

#include "hardware/camera.h"
#include "http/http_util.h"

static const char *TAG = "api_crash";

#define BUILD_ID_LEN 8 /* hex digits, as in /api/system */

/* The CPU's own reasons to stop a program; the common ones in words. ESP-IDF adds a few after them. */
static const char *exception_text(uint32_t cause)
{
    switch (cause) {
    case EXCCAUSE_ILLEGAL:          return "illegal instruction";
    case EXCCAUSE_DIVIDE_BY_ZERO:   return "division by zero";
    case EXCCAUSE_UNALIGNED:        return "unaligned memory access";
    case EXCCAUSE_INSTR_PROHIBITED: return "jump to an invalid address";
    case EXCCAUSE_LOAD_PROHIBITED:  return "read from an invalid address";
    case EXCCAUSE_STORE_PROHIBITED: return "write to an invalid address";
    case XCHAL_EXCCAUSE_NUM + PANIC_RSN_INTWDT_CPU0:
    case XCHAL_EXCCAUSE_NUM + PANIC_RSN_INTWDT_CPU1:
        return "hang: interrupts blocked too long";
    default:                        return "CPU exception";
    }
}

/* Failed checks (assert, ESP_ERROR_CHECK, stack overflow) leave a text; CPU exceptions only a number. */
static void describe_reason(const esp_core_dump_summary_t *summary, char *text, size_t size)
{
    if (esp_core_dump_get_panic_reason(text, size) == ESP_OK) {
        return;
    }
    const uint32_t cause = summary->ex_info.exc_cause;
    const char *what = exception_text(cause);
    if (cause == EXCCAUSE_LOAD_PROHIBITED || cause == EXCCAUSE_STORE_PROHIBITED) {
        snprintf(text, size, "%s (0x%08lx)", what, (unsigned long)summary->ex_info.exc_vaddr);
    } else {
        snprintf(text, size, "%s (cause %lu)", what, (unsigned long)cause);
    }
}

/* A crash may have overwritten the texts in memory; JSON must stay valid. */
static void replace_unprintable(char *text)
{
    for (; *text; text++) {
        if (!isprint((unsigned char)*text)) {
            *text = '?';
        }
    }
}

static cJSON *crash_to_json(const esp_core_dump_summary_t *summary)
{
    char reason[200];
    describe_reason(summary, reason, sizeof(reason));
    replace_unprintable(reason);
    char task[sizeof(summary->exc_task) + 1];
    strlcpy(task, summary->exc_task, sizeof(task));
    replace_unprintable(task);

    cJSON *crash = cJSON_CreateObject();
    cJSON_AddStringToObject(crash, "reason", reason);
    cJSON_AddStringToObject(crash, "task", task);

    char build_id[BUILD_ID_LEN + 1];
    strlcpy(build_id, (const char *)summary->app_elf_sha256, sizeof(build_id));
    cJSON_AddStringToObject(crash, "build_id", build_id);

    const esp_core_dump_bt_info_t *trace = &summary->exc_bt_info;
    cJSON *addresses = cJSON_AddArrayToObject(crash, "backtrace");
    for (uint32_t i = 0; i < trace->depth; i++) {
        char address[12];
        snprintf(address, sizeof(address), "0x%08lx", (unsigned long)trace->bt[i]);
        cJSON_AddItemToArray(addresses, cJSON_CreateString(address));
    }
    cJSON_AddBoolToObject(crash, "backtrace_ok", !trace->corrupted);
    return crash;
}

static esp_err_t handle_get(httpd_req_t *req)
{
    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }
    /* The check compares the checksum: a dump cut short by a power loss doesn't count. */
    esp_core_dump_summary_t summary;
    if (esp_core_dump_image_check() == ESP_OK && esp_core_dump_get_summary(&summary) == ESP_OK) {
        cJSON_AddItemToObject(root, "crash", crash_to_json(&summary));
    } else {
        cJSON_AddNullToObject(root, "crash");
    }
    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

/*
 * Erase the start of the dump, with its size: without that, ESP-IDF sees no dump.
 *
 * Not esp_core_dump_image_erase(): it erases all 64 KB, and other code hardly runs meanwhile.
 * The camera must be off, see camera_pause().
 */
static esp_err_t erase_dump(void)
{
    const esp_partition_t *part =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, NULL);
    ESP_RETURN_ON_FALSE(part, ESP_ERR_NOT_FOUND, TAG, "no coredump partition");
    ESP_RETURN_ON_ERROR(camera_pause(), TAG, "camera busy");
    esp_err_t err = esp_partition_erase_range(part, 0, part->erase_size); /* one sector, 4 KB */
    camera_resume();
    return err;
}

static esp_err_t handle_clear(httpd_req_t *req)
{
    if (erase_dump() != ESP_OK) {
        return http_send_error(req, HTTPD_500, "could not delete the crash dump");
    }
    ESP_LOGI(TAG, "Crash dump deleted");
    return handle_get(req);
}

esp_err_t api_crash_register(httpd_handle_t server)
{
    static const httpd_uri_t get_route = { .uri = "/api/crash", .method = HTTP_GET, .handler = handle_get };
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &get_route), TAG, "register /api/crash");
    ESP_RETURN_ON_ERROR(http_register_command(server, "/api/crash/clear", handle_clear),
                        TAG, "register /api/crash/clear");
    return ESP_OK;
}
