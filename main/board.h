#pragma once

/*
 * Board definition for the Freenove 4WD Car (ESP32-WROVER).
 * The single place for pin numbers and bus addresses — see the "Pinout" section in README.md.
 */

/* ---- I2C bus (shared by PCA9685, PCF8574, VK16K33) ---- */
#define BOARD_I2C_PORT          0   /* I2C controller 0 of the ESP32 */
#define BOARD_I2C_SDA_GPIO      13
#define BOARD_I2C_SCL_GPIO      14

/* 7-bit I2C addresses (ESP-IDF expects the 7-bit form, without the R/W bit) */
#define BOARD_I2C_ADDR_PCA9685  0x5F    /* 16-channel PWM: motors and servos */
#define BOARD_I2C_ADDR_PCF8574  0x20    /* 8-bit I/O expander: line-tracking sensor */
#define BOARD_I2C_ADDR_VK16K33  0x71    /* LED matrix driver */
