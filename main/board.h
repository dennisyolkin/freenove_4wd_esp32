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

/*
 * ---- Buzzer: passive, on GPIO2, driven by the ESP32's LEDC PWM peripheral ----
 * GPIO2 is a strapping pin (read at reset); LEDC only drives it once the firmware runs.
 * The ESP32 board's blue LED is also on GPIO2 (1 kOhm to GND), so it lights while the buzzer sounds.
 */
#define BOARD_BUZZER_GPIO           2
#define BOARD_BUZZER_LEDC_TIMER     0       /* LEDC timer: sets the frequency (pitch) */
#define BOARD_BUZZER_LEDC_CHANNEL   0       /* LEDC channel: connects the timer to the pin */

/*
 * ---- Battery: 2 x 18650 Li-ion in series, measured on GPIO32 (ADC1) through a ~1:4 divider ----
 * GPIO32 is also the WS2812 data line; the two must take turns once the LEDs are implemented.
 * DIVIDER_X1000: battery voltage / pin voltage, times 1000 (fixed point, no float).
 * Calibrate with a multimeter: new = old * multimeter_mv / reported_mv.
 */
#define BOARD_BATTERY_GPIO              32
#define BOARD_BATTERY_DIVIDER_X1000     4000
#define BOARD_BATTERY_CELLS             2
#define BOARD_BATTERY_PRESENT_MIN_MV    3000    /* below this: switched off / USB power only */

/*
 * ---- WS2812 RGB LEDs ----
 * Same pin as the battery divider: the LED driver lends it to the ADC for each battery reading.
 * Full white draws ~60 mA per LED, hence the brightness cap (0..255 scale).
 */
#define BOARD_LEDS_GPIO                 BOARD_BATTERY_GPIO
#define BOARD_LEDS_COUNT                12
#define BOARD_LEDS_BRIGHTNESS           32      /* default, ~12 % */
#define BOARD_LEDS_BRIGHTNESS_MAX       128

/*
 * ---- Photoresistors ("search light") ----
 * Two photoresistors in series between 3.3 V and GND (right one on top), midpoint on ADC1.
 */
#define BOARD_LIGHT_GPIO                33
#define BOARD_LIGHT_SUPPLY_MV           3300

/*
 * ---- Ultrasonic sensor (HC-SR04) at the front ----
 * Both are strapping pins: GPIO12 must not be high at reset (it would select 1.8 V flash);
 * Trig is an input on the sensor, so only our code drives it, and only after boot.
 */
#define BOARD_ULTRASONIC_TRIG_GPIO  12
#define BOARD_ULTRASONIC_ECHO_GPIO  15

/*
 * ---- IR receiver (38 kHz, NEC remote) ----
 * GPIO0 is the boot-mode strapping pin (low at reset = download mode) and also has the BOOT
 * button; the receiver's output idles high, so it doesn't disturb booting.
 */
#define BOARD_IR_GPIO               0
#define BOARD_IR_REMOTE_ADDRESS     0x00    /* NEC address of the kit's 21-key remote */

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

/*
 * ---- Servos on the pan-tilt head (PCA9685 channels, connectors "Servo1"/"Servo2") ----
 * Pan  (Servo1): sits on the shield, turns the head left/right.
 * Tilt (Servo2): sits on the head, tips the sensor up/down; below 80 deg it hits the car.
 * Both were assembled at 90 deg (centre). Pulse widths map 0 deg and 180 deg; adjust them
 * if 90 deg is visibly off-centre on a particular servo.
 */
#define BOARD_SERVO_PAN_CHANNEL     0
#define BOARD_SERVO_PAN_MIN_DEG     0
#define BOARD_SERVO_PAN_MAX_DEG     180
#define BOARD_SERVO_TILT_CHANNEL    1
#define BOARD_SERVO_TILT_MIN_DEG    80
#define BOARD_SERVO_TILT_MAX_DEG    180
#define BOARD_SERVO_HOME_DEG        90
#define BOARD_SERVO_PULSE_0_DEG_US      500
#define BOARD_SERVO_PULSE_180_DEG_US    2500

/*
 * ---- Line-tracking sensor: 3 reflective IR sensors on PCF8574 pins P0..P2 ----
 * A pin reads 1 when its sensor sees a dark line (or nothing: car lifted), 0 on a white surface.
 * Bit 0 = left, as in the vendor code (verified on the car; the tutorial's table has it reversed).
 */
#define BOARD_PCF8574_I2C_HZ        100000  /* the PCF8574's maximum */
#define BOARD_LINE_LEFT_BIT         0
#define BOARD_LINE_MIDDLE_BIT       1
#define BOARD_LINE_RIGHT_BIT        2

/*
 * ---- LED matrix: two 8x8 matrices side by side (16 x 8 LEDs) on the VK16K33 (HT16K33 clone) ----
 * Wiring (verified with a test pattern): chip COM line n drives column n of each matrix;
 * chip ROW lines 0..7 are the rows of the left matrix, ROW 8..15 those of the right one.
 * The flags below correct for how the module is mounted; they map our picture
 * (row 0 = top, column 0 = left, as seen from in front of the car) onto the chip.
 */
#define BOARD_MATRIX_I2C_HZ         400000
#define BOARD_MATRIX_BRIGHTNESS     4       /* 0..15; 15 is glaring and costs battery */
#define BOARD_MATRIX_FLIP_Y         0       /* 1: COM 7 is the top row */
#define BOARD_MATRIX_MIRROR_X       0       /* 1: mirror each 8x8 half left-right */
#define BOARD_MATRIX_SWAP_HALVES    0       /* 1: ROW 8..15 is the left half */
