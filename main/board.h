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

/* ---- PCA9685 PWM controller ---- */
#define BOARD_PCA9685_I2C_HZ    400000  /* chip supports up to 1 MHz; 400 kHz is robust near motor noise */
#define BOARD_PCA9685_PWM_HZ    50      /* fixed by the servos; the motors share this frequency */

/*
 * ---- Motors: PCA9685 channels driving each motor's H-bridge inputs ----
 * IN1 pulsing = forward, IN2 pulsing = reverse, both off = coast.
 * M1/M2 are the left side, M3/M4 the right side (from the vendor's turn logic).
 * DIRECTION: set to -1 if a motor turns the wrong way (wiring/mounting), +1 otherwise.
 */
#define BOARD_MOTOR_M1_IN1      15
#define BOARD_MOTOR_M1_IN2      14
#define BOARD_MOTOR_M1_DIRECTION 1
#define BOARD_MOTOR_M2_IN1      9
#define BOARD_MOTOR_M2_IN2      8
#define BOARD_MOTOR_M2_DIRECTION 1
#define BOARD_MOTOR_M3_IN1      12
#define BOARD_MOTOR_M3_IN2      13
#define BOARD_MOTOR_M3_DIRECTION 1
#define BOARD_MOTOR_M4_IN1      10
#define BOARD_MOTOR_M4_IN2      11
#define BOARD_MOTOR_M4_DIRECTION 1

/* Lowest duty (of 4096) at which the motors reliably start turning; below it they only hum. */
#define BOARD_MOTOR_MIN_DUTY    1600
