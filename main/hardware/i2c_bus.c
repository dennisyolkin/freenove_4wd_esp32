#include "hardware/i2c_bus.h"

#include "esp_check.h"
#include "esp_log.h"

#include "board.h"

static const char *TAG = "i2c_bus";

/* Valid 7-bit addresses; 0x00-0x07 and 0x78-0x7F are reserved by the I2C specification. */
#define ADDR_FIRST 0x08
#define ADDR_LAST  0x77

/* A present chip answers within microseconds; this only matters if the bus is stuck. */
#define PROBE_TIMEOUT_MS 50

/* Filter out spikes shorter than this many I2C module clock cycles (ESP-IDF's typical value). */
#define GLITCH_FILTER_CYCLES 7

static const i2c_bus_known_device_t KNOWN_DEVICES[] = {
    { BOARD_I2C_ADDR_PCF8574, "PCF8574", "line sensor", .optional = false },
    { BOARD_I2C_ADDR_PCA9685, "PCA9685", "motors, servos", .optional = false },
    /* The servo head carries either the ultrasonic sensor or the matrix, usually the sensor. */
    { BOARD_I2C_ADDR_VK16K33, "VK16K33", "LED matrix", .optional = true },
};
#define KNOWN_DEVICE_COUNT (sizeof(KNOWN_DEVICES) / sizeof(KNOWN_DEVICES[0]))

static i2c_master_bus_handle_t s_bus;

esp_err_t i2c_bus_init(void)
{
    ESP_RETURN_ON_FALSE(!s_bus, ESP_ERR_INVALID_STATE, TAG, "already initialised");

    i2c_master_bus_config_t config = {
        .i2c_port = BOARD_I2C_PORT,
        .sda_io_num = BOARD_I2C_SDA_GPIO,
        .scl_io_num = BOARD_I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = GLITCH_FILTER_CYCLES,
        /*
         * The board has its own pull-up resistors; the ESP32's internal ones (~45 kΩ) are
         * much weaker and only act as a backup. Clock speed is chosen per device later.
         */
        .flags.enable_internal_pullup = true,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&config, &s_bus), TAG, "create bus");

    ESP_LOGI(TAG, "Bus ready on SDA=GPIO%d, SCL=GPIO%d", BOARD_I2C_SDA_GPIO, BOARD_I2C_SCL_GPIO);
    return ESP_OK;
}

i2c_master_bus_handle_t i2c_bus_handle(void)
{
    return s_bus;
}

size_t i2c_bus_known_devices(const i2c_bus_known_device_t **devices)
{
    *devices = KNOWN_DEVICES;
    return KNOWN_DEVICE_COUNT;
}

esp_err_t i2c_bus_scan(i2c_bus_scan_result_t *result)
{
    ESP_RETURN_ON_FALSE(s_bus, ESP_ERR_INVALID_STATE, TAG, "bus not initialised");
    ESP_RETURN_ON_FALSE(result, ESP_ERR_INVALID_ARG, TAG, "result is NULL");
    result->count = 0;

    for (uint8_t addr = ADDR_FIRST; addr <= ADDR_LAST; addr++) {
        /*
         * A probe sends START + address + STOP. A chip with that address pulls SDA low
         * for the ACK bit (ESP_OK); if nobody does, the driver reports ESP_ERR_NOT_FOUND.
         * The bus handle's internal lock makes this safe alongside other drivers' traffic.
         */
        esp_err_t err = i2c_master_probe(s_bus, addr, PROBE_TIMEOUT_MS);
        if (err == ESP_OK) {
            if (result->count < I2C_BUS_SCAN_MAX) {
                result->addresses[result->count++] = addr;
            }
        } else if (err != ESP_ERR_NOT_FOUND) {
            /*
             * Timeout: SDA or SCL is held low, so further probes would fail too. Typical cause on
             * this car: a chip without power (e.g. the LED matrix on USB-only power) pulls the
             * lines low through its input protection diodes. Also possible: a miswired cable.
             */
            ESP_LOGE(TAG, "Probe of 0x%02X failed: %s", addr, esp_err_to_name(err));
            ESP_LOGE(TAG, "Bus held low: is the battery on? (the LED matrix blocks the bus without it)");
            return err;
        }
    }
    return ESP_OK;
}

bool i2c_bus_probe(uint8_t address)
{
    return s_bus && i2c_master_probe(s_bus, address, PROBE_TIMEOUT_MS) == ESP_OK;
}

bool i2c_bus_scan_contains(const i2c_bus_scan_result_t *result, uint8_t address)
{
    for (size_t i = 0; i < result->count; i++) {
        if (result->addresses[i] == address) {
            return true;
        }
    }
    return false;
}

static bool is_known(uint8_t address)
{
    for (size_t i = 0; i < KNOWN_DEVICE_COUNT; i++) {
        if (KNOWN_DEVICES[i].address == address) {
            return true;
        }
    }
    return false;
}

esp_err_t i2c_bus_check(void)
{
    i2c_bus_scan_result_t scan;
    ESP_RETURN_ON_ERROR(i2c_bus_scan(&scan), TAG, "scan");

    bool all_found = true;
    for (size_t i = 0; i < KNOWN_DEVICE_COUNT; i++) {
        const i2c_bus_known_device_t *dev = &KNOWN_DEVICES[i];
        if (i2c_bus_scan_contains(&scan, dev->address)) {
            ESP_LOGI(TAG, "0x%02X %s (%s): found", dev->address, dev->chip, dev->role);
        } else if (dev->optional) {
            ESP_LOGI(TAG, "0x%02X %s (%s): not connected (optional)", dev->address, dev->chip, dev->role);
        } else {
            ESP_LOGW(TAG, "0x%02X %s (%s): MISSING", dev->address, dev->chip, dev->role);
            all_found = false;
        }
    }
    for (size_t i = 0; i < scan.count; i++) {
        if (!is_known(scan.addresses[i])) {
            ESP_LOGI(TAG, "0x%02X: unexpected device", scan.addresses[i]);
        }
    }

    if (!all_found) {
        ESP_LOGW(TAG, "Missing chips: check their cable");
        return ESP_ERR_NOT_FOUND;
    }
    return ESP_OK;
}
