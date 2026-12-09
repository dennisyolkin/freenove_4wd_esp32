# Freenove 4WD Car — ESP32 Firmware

Custom firmware for the [Freenove 4WD Car Kit for ESP32](https://github.com/Freenove/Freenove_4WD_Car_Kit_for_ESP32), written from scratch with [ESP-IDF](https://github.com/espressif/esp-idf).

> [!NOTE]
> This is a learning project. The firmware is built **incrementally**, one small feature at a time,
> instead of porting the vendor's Arduino sketches wholesale.

## Goals

- Learn ESP-IDF, FreeRTOS and embedded C on real hardware.
- Control and diagnose the car from a browser over Wi-Fi.
- Grow towards autonomous behaviour (obstacle avoidance, line following, self-driving experiments).

## Roadmap

- [x] **Scaffold** — empty ESP-IDF project, README, CLAUDE.md
- [ ] **Frontend stack** — choose technologies for the web UI (structured, readable code — not a single HTML file)
- [ ] **Connectivity** — Wi-Fi connection, HTTP server, basic web page
- [ ] **Diagnostics UI** — controls and readouts for motors, LEDs, servos, buzzer and sensors
- [ ] **IR remote** — drive the car with the included IR remote control
- [ ] **Autonomy** — obstacle avoidance, line tracking, self-driving algorithms

## Hardware

| Component | Notes |
|---|---|
| ESP32-WROVER board | Main controller (Wi-Fi, Bluetooth, PSRAM, camera connector) |
| 4 × DC motors | Driven via PCA9685 PWM controller (I²C) + motor driver |
| 2 × servos | Pan/tilt for the ultrasonic sensor / camera, also on the PCA9685 |
| Ultrasonic sensor (HC-SR04) | Distance measurement |
| Line-tracking module | 3 IR reflective sensors, read via PCF8574 I/O expander (I²C) |
| Photoresistors | Light following |
| WS2812 RGB LEDs | Addressable LEDs |
| LED matrix | I²C (VK16K33) "emotion" display |
| Buzzer | Simple tone output |
| IR receiver | For the included IR remote |
| Battery voltage sense | ADC input |
| Camera (OV2640 / GC0308) | Optional |

Exact pin assignments and I²C addresses are documented as each module is implemented
(source: the vendor tutorial and schematic).

## Project structure

```text
.
├── CMakeLists.txt        # Top-level ESP-IDF project file
├── sdkconfig.defaults    # Committed default configuration (sdkconfig itself is generated)
├── main/
│   ├── CMakeLists.txt    # Component registration for the app
│   └── main.c            # app_main() entry point
├── README.md
└── CLAUDE.md             # Guidance for the AI pair-programmer
```

The layout will grow (e.g. `components/` for drivers, a folder for the web UI) as features are added.

## Getting started

### Prerequisites

- [ESP-IDF v6.1](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/index.html)
- USB driver for the board's CH340 USB-serial chip (if your OS does not include it)

### Build and flash

```bash
# Activate the ESP-IDF environment (path depends on your installation)
source ~/.espressif/tools/activate_idf_v6.1.sh

idf.py build
idf.py -p <PORT> flash monitor
```

On macOS the port usually looks like `/dev/cu.usbserial-XXXX` or `/dev/cu.wchusbserial-XXXX`.
Exit the serial monitor with `Ctrl+]`.

### Configuration

Default settings live in `sdkconfig.defaults`. To change settings interactively:

```bash
idf.py menuconfig
```

## References

- [Freenove 4WD Car Kit for ESP32](https://github.com/Freenove/Freenove_4WD_Car_Kit_for_ESP32) — vendor tutorial and Arduino sketches
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/)
