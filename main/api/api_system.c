#include "api/api_system.h"

#include <stdio.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_image_format.h"
#include "esp_mac.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_psram.h"
#include "sdkconfig.h"

#include "http/http_util.h"

#define BUILD_ID_LEN 8 /* hex digits */

static void add_chip(cJSON *root)
{
    esp_chip_info_t info;
    esp_chip_info(&info);

    char revision[12];
    snprintf(revision, sizeof(revision), "v%u.%u", info.revision / 100, info.revision % 100);

    cJSON *chip = cJSON_AddObjectToObject(root, "chip");
    cJSON_AddStringToObject(chip, "model", CONFIG_IDF_TARGET);
    cJSON_AddStringToObject(chip, "revision", revision);
    cJSON_AddNumberToObject(chip, "cores", info.cores);
    cJSON_AddNumberToObject(chip, "cpu_mhz", CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ); /* fixed: no frequency scaling */

    uint8_t mac[6];
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
        char text[18]; /* "aa:bb:cc:dd:ee:ff" + NUL */
        snprintf(text, sizeof(text), MACSTR, MAC2STR(mac));
        cJSON_AddStringToObject(chip, "mac", text);
    } else {
        cJSON_AddNullToObject(chip, "mac");
    }
}

static void add_firmware(cJSON *root)
{
    const esp_app_desc_t *app = esp_app_get_description();
    char built[sizeof(app->date) + sizeof(app->time) + 1];
    snprintf(built, sizeof(built), "%s %s", app->date, app->time);

    /* Start of the ELF file's SHA-256: differs for every build, unlike the version ("-dirty") and
     * the date, which ESP-IDF only refreshes when it recompiles the file containing it. */
    char build_id[BUILD_ID_LEN + 1];
    esp_app_get_elf_sha256(build_id, sizeof(build_id));

    cJSON *fw = cJSON_AddObjectToObject(root, "firmware");
    cJSON_AddStringToObject(fw, "version", app->version);
    cJSON_AddStringToObject(fw, "build_id", build_id);
    cJSON_AddStringToObject(fw, "built", built);
    cJSON_AddStringToObject(fw, "idf", app->idf_ver);
}

/* What an app slot holds, or null if it is empty. Reads only the image headers from flash. */
static void add_image(cJSON *slot, const esp_partition_t *part)
{
    esp_app_desc_t app;
    const esp_partition_pos_t pos = { .offset = part->address, .size = part->size };
    esp_image_metadata_t meta;
    if (esp_ota_get_partition_description(part, &app) != ESP_OK ||
        esp_image_get_metadata(&pos, &meta) != ESP_OK) {
        cJSON_AddNullToObject(slot, "image");
        return;
    }
    cJSON *image = cJSON_AddObjectToObject(slot, "image");
    cJSON_AddStringToObject(image, "version", app.version);
    cJSON_AddNumberToObject(image, "size_bytes", meta.image_len);
}

static void add_slots(cJSON *root)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    cJSON *slots = cJSON_AddArrayToObject(root, "slots");

    /* esp_partition_next() frees the iterator when it reaches the end (returns NULL). */
    for (esp_partition_iterator_t it =
             esp_partition_find(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, NULL);
         it; it = esp_partition_next(it)) {
        const esp_partition_t *part = esp_partition_get(it);
        cJSON *slot = cJSON_CreateObject();
        cJSON_AddStringToObject(slot, "label", part->label);
        cJSON_AddNumberToObject(slot, "size_bytes", part->size);
        cJSON_AddBoolToObject(slot, "running", part == running);
        add_image(slot, part);
        cJSON_AddItemToArray(slots, slot);
    }
}

static esp_err_t handle_get_system(httpd_req_t *req)
{
    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return http_send_error(req, HTTPD_500, "out of memory");
    }

    add_chip(root);
    uint32_t flash_bytes = 0;
    esp_flash_get_physical_size(NULL, &flash_bytes); /* NULL = the main flash chip; stays 0 on error */
    cJSON_AddNumberToObject(root, "flash_bytes", flash_bytes);
    cJSON_AddNumberToObject(root, "psram_bytes", esp_psram_get_size());
    add_firmware(root);
    add_slots(root);

    esp_err_t err = http_send_json(req, root);
    cJSON_Delete(root);
    return err;
}

esp_err_t api_system_register(httpd_handle_t server)
{
    static const httpd_uri_t route = {
        .uri = "/api/system",
        .method = HTTP_GET,
        .handler = handle_get_system,
    };
    return httpd_register_uri_handler(server, &route);
}
