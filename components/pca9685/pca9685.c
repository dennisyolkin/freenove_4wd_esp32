#include "pca9685.h"

#include <stdlib.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"

static const char *TAG = "pca9685";

/* ---- Registers (datasheet section 7.3) ---- */
#define REG_MODE1           0x00
#define REG_LED0_ON_L       0x06    /* channel n starts at 0x06 + 4*n: ON_L, ON_H, OFF_L, OFF_H */
#define REG_ALL_LED_OFF_H   0xFD
#define REG_PRE_SCALE       0xFE

/* MODE1 bits */
#define MODE1_AI            (1 << 5)    /* register auto-increment */
#define MODE1_SLEEP         (1 << 4)    /* oscillator off; required to write PRE_SCALE */
#define MODE1_ALLCALL       (1 << 0)    /* respond to LED All Call address 0x70 (we leave it off) */

/* Bit 4 of LEDn_ON_H / LEDn_OFF_H: output fully on / fully off (OFF wins if both are set). */
#define LED_FULL_BIT        (1 << 4)

#define INTERNAL_OSC_HZ     25000000
#define PRESCALE_MIN        3       /* -> 1526 Hz */
#define PRESCALE_MAX        255     /* -> 24 Hz */
#define OSC_STARTUP_US      500     /* oscillator start-up time after leaving sleep */

#define I2C_TIMEOUT_MS      50

struct pca9685 {
    i2c_master_dev_handle_t i2c;
    uint8_t prescale;   /* one PWM tick lasts (prescale + 1) / 25 MHz */
};

static esp_err_t write_regs(pca9685_handle_t dev, uint8_t reg, const uint8_t *data, size_t len)
{
    /* One transaction: register address followed by the data bytes (auto-increment fills the next registers). */
    uint8_t buf[1 + 8];
    ESP_RETURN_ON_FALSE(len <= sizeof(buf) - 1, ESP_ERR_INVALID_SIZE, TAG, "write too long");
    buf[0] = reg;
    for (size_t i = 0; i < len; i++) {
        buf[1 + i] = data[i];
    }
    return i2c_master_transmit(dev->i2c, buf, 1 + len, I2C_TIMEOUT_MS);
}

static esp_err_t write_reg(pca9685_handle_t dev, uint8_t reg, uint8_t value)
{
    return write_regs(dev, reg, &value, 1);
}

/* Encode a duty value into the 4 bytes ON_L, ON_H, OFF_L, OFF_H of one channel. */
static void encode_duty(uint16_t duty, uint8_t out[4])
{
    if (duty == 0) {
        /* full OFF */
        out[0] = 0; out[1] = 0; out[2] = 0; out[3] = LED_FULL_BIT;
    } else if (duty >= PCA9685_DUTY_MAX) {
        /* full ON */
        out[0] = 0; out[1] = LED_FULL_BIT; out[2] = 0; out[3] = 0;
    } else {
        /* On at count 0, off at count `duty` (0..4095 counter per PWM period). */
        out[0] = 0;
        out[1] = 0;
        out[2] = duty & 0xFF;
        out[3] = (duty >> 8) & 0x0F;
    }
}

static esp_err_t set_frequency(pca9685_handle_t dev, uint32_t hz)
{
    /* prescale = round(osc / (4096 * f)) - 1  (datasheet 7.3.5) */
    uint32_t prescale = (INTERNAL_OSC_HZ + 2048 * hz) / (4096 * hz) - 1;
    ESP_RETURN_ON_FALSE(prescale >= PRESCALE_MIN && prescale <= PRESCALE_MAX, ESP_ERR_INVALID_ARG,
                        TAG, "frequency %lu Hz out of range", (unsigned long)hz);

    /* PRE_SCALE can only be written while the oscillator is stopped (SLEEP = 1). */
    ESP_RETURN_ON_ERROR(write_reg(dev, REG_MODE1, MODE1_AI | MODE1_SLEEP), TAG, "sleep");
    ESP_RETURN_ON_ERROR(write_reg(dev, REG_PRE_SCALE, (uint8_t)prescale), TAG, "prescale");
    ESP_RETURN_ON_ERROR(write_reg(dev, REG_MODE1, MODE1_AI), TAG, "wake");
    esp_rom_delay_us(OSC_STARTUP_US);
    dev->prescale = (uint8_t)prescale;

    ESP_LOGI(TAG, "PWM frequency %lu Hz (prescale %lu)", (unsigned long)hz, (unsigned long)prescale);
    return ESP_OK;
}

esp_err_t pca9685_create(i2c_master_bus_handle_t bus, const pca9685_config_t *config,
                         pca9685_handle_t *out)
{
    ESP_RETURN_ON_FALSE(bus && config && out, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    pca9685_handle_t dev = calloc(1, sizeof(*dev));
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_NO_MEM, TAG, "no memory");

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = config->address,
        .scl_speed_hz = config->scl_speed_hz,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &dev_config, &dev->i2c);
    if (err != ESP_OK) {
        free(dev);
        ESP_LOGE(TAG, "add device: %s", esp_err_to_name(err));
        return err;
    }

    /*
     * The chip keeps its outputs running across an ESP32 reset (it has its own power and
     * oscillator), so a motor that was spinning before a crash would still be spinning.
     * Stop everything first — a single-byte write, which works before auto-increment is on.
     */
    err = write_reg(dev, REG_ALL_LED_OFF_H, LED_FULL_BIT);
    if (err == ESP_OK) {
        /* Auto-increment on; ALLCALL off frees address 0x70 on the bus. */
        err = set_frequency(dev, config->pwm_freq_hz);
    }
    if (err != ESP_OK) {
        i2c_master_bus_rm_device(dev->i2c);
        free(dev);
        ESP_LOGE(TAG, "init at 0x%02X failed: %s", config->address, esp_err_to_name(err));
        return err;
    }

    *out = dev;
    return ESP_OK;
}

esp_err_t pca9685_set_duty(pca9685_handle_t dev, uint8_t channel, uint16_t duty)
{
    ESP_RETURN_ON_FALSE(dev && channel < PCA9685_CHANNEL_COUNT, ESP_ERR_INVALID_ARG, TAG, "bad channel");
    uint8_t data[4];
    encode_duty(duty, data);
    return write_regs(dev, REG_LED0_ON_L + 4 * channel, data, sizeof(data));
}

esp_err_t pca9685_set_duty_pair(pca9685_handle_t dev, uint8_t first_channel,
                                uint16_t duty_first, uint16_t duty_second)
{
    ESP_RETURN_ON_FALSE(dev && first_channel + 1 < PCA9685_CHANNEL_COUNT, ESP_ERR_INVALID_ARG,
                        TAG, "bad channel");
    uint8_t data[8];
    encode_duty(duty_first, &data[0]);
    encode_duty(duty_second, &data[4]);
    return write_regs(dev, REG_LED0_ON_L + 4 * first_channel, data, sizeof(data));
}

esp_err_t pca9685_all_off(pca9685_handle_t dev)
{
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_INVALID_ARG, TAG, "dev is NULL");
    return write_reg(dev, REG_ALL_LED_OFF_H, LED_FULL_BIT);
}

esp_err_t pca9685_set_pulse_us(pca9685_handle_t dev, uint8_t channel, uint32_t pulse_us)
{
    ESP_RETURN_ON_FALSE(dev, ESP_ERR_INVALID_ARG, TAG, "dev is NULL");
    /*
     * One tick = (prescale + 1) / 25 MHz, i.e. there are 25 / (prescale + 1) ticks per microsecond.
     * Integer maths, rounded to the nearest tick: 1500 us at prescale 121 -> 307 ticks.
     */
    const uint32_t ticks_per_us_num = INTERNAL_OSC_HZ / 1000000;   /* 25 */
    const uint32_t div = dev->prescale + 1;
    uint32_t ticks = (pulse_us * ticks_per_us_num + div / 2) / div;
    ESP_RETURN_ON_FALSE(ticks < PCA9685_DUTY_MAX, ESP_ERR_INVALID_ARG, TAG,
                        "pulse %lu us is longer than the PWM period", (unsigned long)pulse_us);
    return pca9685_set_duty(dev, channel, (uint16_t)ticks);
}
