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
- [x] **Frontend stack** — Vite + Preact + Signals + TypeScript, embedded gzipped into the firmware
- [x] **Connectivity** — Wi-Fi connection, HTTP server, basic web page
  - [x] Wi-Fi station mode with auto-reconnect, mDNS (`minicar.local`)
  - [x] HTTP server + `/api/status`
  - [x] Web app skeleton, built and embedded by CMake
- [ ] **Hardware drivers**
  - [x] I²C bus + boot-time chip check (`/api/i2c`)
  - [x] PCA9685 driver + motors (`/api/motors`)
  - [x] Servos on the pan-tilt head (`/api/servos`)
  - [x] Line-tracking sensor (`/api/line`)
  - [x] LED matrix (`/api/matrix`)
  - [x] Buzzer (`/api/buzzer`)
  - [x] Battery voltage (in `/api/status`)
  - [x] Ultrasonic distance (`/api/distance`)
  - [x] Photoresistors (`/api/light`)
  - [x] WS2812 RGB LEDs (`/api/leds`, shares GPIO32 with the battery reading)
  - [ ] Camera
- [ ] **IR remote** — drive the car with the included IR remote control
  - [x] Receive and decode keys (`/api/ir`)
  - [ ] Key actions: driving, servos, horn
- [ ] **Diagnostics UI** — controls and readouts for motors, LEDs, servos, buzzer and sensors
- [ ] **OTA updates** — flash layout and bootloader rollback ready; update mechanism to do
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

### Pinout

Source: Freenove tutorial (pin table, schematic notes) and the vendor Arduino sketches.

| GPIO | Function | Notes |
|---|---|---|
| 13 | I²C SDA | Shared bus, see I²C devices below |
| 14 | I²C SCL | |
| 32 | Battery voltage (ADC1) / WS2812 data | **Time-shared**: battery is read through a ~1:4 divider (8.4 V → ~2.1 V) on the same line that drives the LEDs |
| 33 | Photoresistors ("search light", ADC1) | Two photoresistors as a divider: below half of 3.3 V = brighter on the left |
| 12 | Ultrasonic Trig (output) | Strapping pin (flash voltage) — must be low at reset |
| 15 | Ultrasonic Echo (input) | Strapping pin (boot log output) |
| 2 | Buzzer + blue on-board LED | Strapping pin; the LED (via 1 kΩ to GND) lights while the buzzer sounds |
| 0 | IR receiver | Strapping pin (boot mode) — the receiver idles high, so normal boot is unaffected |
| 1 / 3 | UART0 TX / RX | USB serial (flashing, logs) |
| 4, 5, 18, 19, 21, 22, 23, 25, 34, 35, 36, 39 | Camera data / sync / clock | Reserved for the camera; 34–39 are input-only |
| 26 / 27 | Camera SCCB SDA / SCL | Separate bus for camera configuration |

GPIO 16/17 are used internally by the WROVER module's PSRAM and are not available.

### I²C devices (GPIO 13/14)

| Address | Chip | Drives |
|---|---|---|
| `0x5F` | PCA9685 16-channel PWM | 4 DC motors (via motor drivers) and 2 servos |
| `0x20` | PCF8574 I/O expander | 3-channel line-tracking sensor |
| `0x71` | VK16K33 LED driver | LED matrix ("emotion" display) |
| `0x70` | PCA9685 *LED All Call* | Not a separate chip: the PCA9685 answers this broadcast address after power-up, until our driver disables it (so it only shows in the boot scan) |

The boot log reports each chip as found or missing (`i2c_bus` tag); `GET /api/i2c` runs the same scan live.

> [!WARNING]
> On USB power alone, the PCA9685 and PCF8574 work, but the **LED matrix gets no proper supply** and its
> input protection diodes pull SDA/SCL low. That blocks the **whole** I²C bus (every transfer times out,
> and resetting the ESP32 doesn't help). With the matrix connected, switch the battery on, or unplug
> the matrix while working on USB only.

## Flash layout

The 4 MB flash is partitioned for over-the-air (OTA) updates from day one
([`partitions.csv`](partitions.csv)), so enabling OTA later won't require re-flashing over USB:

| Offset | Size | Partition | Purpose |
|---|---|---|---|
| `0x1000` | — | bootloader | Picks which app slot to boot (app rollback enabled) |
| `0x8000` | — | partition table | This layout |
| `0x9000` | 24 KB | `nvs` | Key-value storage (Wi-Fi calibration, settings) |
| `0xF000` | 8 KB | `otadata` | Which OTA slot is active |
| `0x11000` | 4 KB | `phy_init` | RF calibration data |
| `0x20000` | 1920 KB | `ota_0` | App slot A (USB flashing writes here) |
| `0x200000` | 1920 KB | `ota_1` | App slot B |
| `0x3E0000` | 64 KB | `coredump` | Crash dumps (reserved, not enabled yet) |

> [!IMPORTANT]
> The bootloader and partition table can only be changed over USB. After changing either one,
> do a clean flash: `idf.py -p <PORT> erase-flash flash`.

## Project structure

```text
.
├── CMakeLists.txt        # Top-level ESP-IDF project file
├── sdkconfig.defaults    # Committed default configuration (sdkconfig itself is generated)
├── partitions.csv        # Flash layout (OTA-ready)
├── main/
│   ├── CMakeLists.txt    # Component registration for the app
│   ├── Kconfig.projbuild # "Minicar configuration" menu (Wi-Fi, hostname)
│   ├── idf_component.yml # External components (mDNS, cJSON)
│   ├── main.c            # app_main(): system init, wires modules together
│   ├── board.h           # Pins, I²C addresses, motor channels (single source of truth)
│   ├── net/              # Connectivity
│   │   ├── wifi.c/.h         # Wi-Fi station connection + auto-reconnect
│   │   └── discovery.c/.h    # mDNS announcement (<hostname>.local, _http._tcp)
│   ├── http/             # Web server plumbing
│   │   ├── http_server.c/.h  # HTTP server setup + route table
│   │   ├── http_util.c/.h    # Shared JSON request / response / error helpers
│   │   └── web_ui.c/.h       # GET / — serves the embedded web UI
│   ├── hardware/         # This car's devices, built on the drivers in components/
│   │   ├── i2c_bus.c/.h      # Shared I²C bus, scan and boot-time chip check
│   │   ├── motors.c/.h       # 4 DC motors: percent speeds, dead zone, auto-stop
│   │   ├── servos.c/.h       # Pan/tilt servos: angle limits, home position
│   │   ├── line_sensor.c/.h  # 3-channel line-tracking sensor (via PCF8574)
│   │   ├── led_matrix.c/.h   # 16x8 LED matrix: framebuffer, orientation, brightness
│   │   ├── buzzer.c/.h       # Passive buzzer on LEDC PWM; background note sequencer
│   │   ├── adc1.c/.h         # Shared ADC1 unit + factory calibration
│   │   ├── battery.c/.h      # Battery voltage (ADC1)
│   │   ├── ultrasonic.c/.h   # Distance in mm: ping spacing, median of several pings
│   │   ├── ir_remote.c/.h    # Kit remote: key table, last key received
│   │   ├── light_sensor.c/.h # Photoresistors: which side is brighter
│   │   └── leds.c/.h         # 12 RGB LEDs: colours, brightness, lends GPIO32 to the battery ADC
│   └── api/              # One file per REST resource
│       ├── api_status.c/.h   # GET /api/status
│       ├── api_i2c.c/.h      # GET /api/i2c
│       ├── api_motors.c/.h   # POST /api/motors, /api/motors/stop
│       ├── api_servos.c/.h   # GET/POST /api/servos
│       ├── api_line.c/.h     # GET /api/line
│       ├── api_matrix.c/.h   # GET/POST /api/matrix
│       ├── api_buzzer.c/.h   # POST /api/buzzer, /api/buzzer/stop
│       ├── api_distance.c/.h # GET /api/distance
│       ├── api_ir.c/.h       # GET /api/ir
│       ├── api_light.c/.h    # GET /api/light
│       └── api_leds.c/.h     # GET/POST /api/leds, POST /api/leds/off
├── components/
│   ├── hcsr04/           # Reusable HC-SR04 ultrasonic driver (MCPWM capture)
│   ├── ht16k33/          # Reusable HT16K33 (VK16K33) LED matrix driver
│   ├── nec_rx/           # Reusable NEC IR receiver (RMT)
│   ├── pca9685/          # Reusable PCA9685 16-channel PWM driver
│   ├── ws2812/           # Reusable WS2812 RGB LED driver (RMT transmit)
│   └── pcf8574/          # Reusable PCF8574 8-bit I/O expander driver
├── web/                  # Web UI (Vite + Preact + TypeScript)
│   ├── index.html        # Page shell
│   ├── vite.config.ts    # Dev proxy to the car, single-file build, gzip step
│   └── src/
│       ├── main.tsx      # Entry point
│       ├── app.tsx       # Page layout
│       ├── api/          # Typed API client + JSON types (mirror main/api/api_*.c)
│       ├── state/        # Signals: shared state and data loading
│       ├── components/   # UI components, each with its own CSS module
│       ├── styles/       # Global styles and theme variables
│       └── utils/        # Formatting helpers
├── README.md
└── CLAUDE.md             # Guidance for the AI pair-programmer
```

Reusable chip drivers live in `components/`; car-specific modules (which channel drives which wheel) live in `main/`.

## Getting started

### Prerequisites

- [ESP-IDF v6.1](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/index.html)
- [Node.js](https://nodejs.org/) (current LTS) — `idf.py build` also builds the web UI
- USB driver for the board's CH340 USB-serial chip (if your OS does not include it)

### Configure Wi-Fi

The car joins your existing Wi-Fi network. Credentials are set in menuconfig and stored in the
git-ignored `sdkconfig` file, so they never end up in the repository:

```bash
idf.py menuconfig
```

Go to **Minicar configuration → Wi-Fi**, enter the SSID and password, then save and exit.
Under **Minicar configuration → Hostname** you can change the network name (default `minicar`).

### Build and flash

```bash
# Activate the ESP-IDF environment (path depends on your installation)
source ~/.espressif/tools/activate_idf_v6.1.sh

idf.py build
idf.py -p <PORT> flash monitor
```

On macOS the port usually looks like `/dev/cu.usbserial-XXXX` or `/dev/cu.wchusbserial-XXXX`.
Exit the serial monitor with `Ctrl+]`.

Once connected, the log shows the car's IP address, and it is reachable as `minicar.local`:

```bash
ping minicar.local
```

Then open **http://minicar.local/** in a browser.

> [!NOTE]
> The car uses IPv4 plus an IPv6 **link-local** address (`fe80::…`) only. The IPv6 address lets mDNS
> answer IPv6 lookups right away; without it, macOS waits 5 s for an answer on every fresh lookup.
> Public IPv6 addresses (SLAAC) are deliberately disabled, so the unauthenticated API is never
> reachable from outside the local network.

### Configuration

Project-wide defaults live in `sdkconfig.defaults`; personal settings (like Wi-Fi credentials)
stay in the generated `sdkconfig`.

## Web UI

The UI in [`web/`](web/) is a Vite + Preact + TypeScript app. `idf.py build` builds it automatically:
`npm ci` runs when `package-lock.json` changes, and `tsc` + `vite build` run when a file in `web/`
changes. The result is a single `index.html` (JS and CSS inlined), gzipped to ~11 KB and embedded
into the firmware, where it is served at `/`.

For UI work you don't need to reflash: run the dev server on your computer. It reloads on every
save and forwards `/api/*` requests to the car.

```bash
cd web
npm install
npm run dev
```

The car is expected at `http://minicar.local`; use another address with
`CAR_URL=http://192.168.1.42 npm run dev`.

| Command | Description |
|---|---|
| `npm run dev` | Dev server with hot reload |
| `npm run build` | Type-check and build into `web/dist/` |
| `npm run format` | Format all files with Prettier |

## HTTP API

| Method | Path | Description |
|---|---|---|
| `GET` | `/` | Web UI (embedded, gzipped) |
| `GET` | `/api/status` | System health: uptime, heap, Wi-Fi, battery, firmware version and partition, last reset reason |
| `GET` | `/api/i2c` | Live I²C scan: each expected chip with `found`, plus `unexpected` addresses |
| `POST` | `/api/motors` | Drive for a limited time, then stop automatically (see below) |
| `POST` | `/api/motors/stop` | Stop all motors immediately |
| `GET` | `/api/servos` | Servo names, limits and last commanded angles |
| `POST` | `/api/servos` | Move a servo: `{"servo":"pan","angle":45}` |
| `GET` | `/api/line` | Line sensor: `{"left":false,"middle":true,"right":false}` |
| `GET` | `/api/matrix` | LED matrix picture (8 text rows) and brightness |
| `POST` | `/api/matrix` | Show a picture and/or set the brightness (see below) |
| `POST` | `/api/buzzer` | Play a melody in the background (see below) |
| `POST` | `/api/buzzer/stop` | Stop the buzzer immediately |
| `GET` | `/api/distance` | Ultrasonic distance in mm, or `null` when nothing is in range |
| `GET` | `/api/ir` | Last key received from the IR remote, and the number of presses |
| `GET` | `/api/light` | Which side of the car gets more light (photoresistors) |
| `GET` | `/api/leds` | Colours of the 12 RGB LEDs and the brightness |
| `POST` | `/api/leds` | Set all LEDs (`color`), each LED (`leds`) and/or `brightness` |
| `POST` | `/api/leds/off` | Switch all LEDs off |

```bash
curl http://minicar.local/api/status
```

```json
{
  "uptime_s": 1234,
  "heap": { "free": 182340, "min_free": 170112 },
  "wifi": { "connected": true, "ssid": "HomeNet", "rssi": -58, "ip": "192.168.1.42" },
  "battery": { "present": true, "voltage_mv": 8100, "percent": 85 },
  "firmware": { "version": "e4e1e12", "idf": "v6.1", "partition": "ota_0" },
  "reset_reason": "power_on"
}
```

Errors are returned as `{"error": "<message>"}` with a matching HTTP status code.

`battery` is `{"present": false}` when the battery is switched off (USB power only), and `null` if it
can't be read. `percent` is a rough estimate from a Li-ion voltage table; the voltage drops a little
while the motors run. To calibrate, measure the battery with a multimeter and adjust
`BOARD_BATTERY_DIVIDER_X1000` in `main/board.h`: new = old × multimeter_mv / reported_mv.

### Motors

Speeds are percent, `-100..100` (negative = reverse). Any non-zero speed is mapped above the motors'
dead zone (duty 1600/4096), so `1` already turns a wheel slowly. **Every command stops by itself**
after `duration_ms` (default 1000, max 5000): a lost request can't leave the car driving away.

```bash
# Both sides forward at 60 % for 1 s
curl -X POST http://minicar.local/api/motors -d '{"left":60,"right":60,"duration_ms":1000}'

# One wheel (m1..m4) for diagnostics; the other wheels stop
curl -X POST http://minicar.local/api/motors -d '{"wheel":"m1","speed":60}'

curl -X POST http://minicar.local/api/motors/stop
```

M1/M2 are the left side, M3/M4 the right side. A motor that turns the wrong way is fixed with its
`BOARD_MOTOR_Mx_DIRECTION` in `main/board.h`. The motors need the battery switched on.

### Servos

The pan-tilt head has two servos: `pan` (left/right, 0–180°) and `tilt` (up/down, 80–180°; lower
would hit the car). Both centre at 90° on boot. Angles outside the limits are rejected with 400.
A servo can't report its position, so `angle` is the last *commanded* angle.

```bash
curl http://minicar.local/api/servos
curl -X POST http://minicar.local/api/servos -d '{"servo":"pan","angle":45}'
```

### Line sensor

Three reflective infrared sensors under the front of the car, read through the PCF8574.
`true` means the sensor sees a dark line, or no surface at all (car lifted); `false` means a light
surface. Direct sunlight contains enough infrared to blind them.

```bash
curl http://minicar.local/api/line
```

### LED matrix

Two 8×8 matrices side by side (16×8 LEDs). A picture is 8 rows, top to bottom, of 16 characters:
`.` = off, `#` = on, as seen from in front of the car. Brightness is `0..15` (default 4); `0` is
the dimmest level, not off — send an all-`.` picture to blank the display. The display is blank
after boot. A request is validated as a whole: a bad one changes nothing.

```bash
curl -X POST http://minicar.local/api/matrix -d '{"rows":[
  "................",
  "..##........##..",
  ".#..#......#..#.",
  ".#..#......#..#.",
  "..##........##..",
  "................",
  "....########....",
  "................"],
  "brightness": 4}'
```

If the module is mounted differently, `BOARD_MATRIX_FLIP_Y`, `_MIRROR_X` and `_SWAP_HALVES` in
`main/board.h` fix the orientation.

### Buzzer

A passive buzzer on GPIO2: the frequency is the pitch, and it is loudest around 2 kHz. A melody is
a list of `[freq_hz, duration_ms]` notes (`0` Hz = pause, else 50–10000 Hz; 10–5000 ms per note;
at most 32 notes and 10 s). It plays in the background; a new melody replaces the current one.

```bash
curl -X POST http://minicar.local/api/buzzer -d '{"notes":[[2000,150]]}'
curl -X POST http://minicar.local/api/buzzer -d '{"notes":[[2000,100],[0,100],[2000,100],[0,100],[2000,100]]}'
curl -X POST http://minicar.local/api/buzzer/stop
```

### Distance

The HC-SR04 holds its Echo pin high for the sound's round trip; the ESP32's MCPWM capture unit
timestamps both edges in hardware, and distance = time × 343 m/s ÷ 2. Each request returns the
median of 3 pings (about 180 ms), which ignores an occasional bad reading. Reliable range is about
2–200 cm; soft or steeply angled surfaces may reflect no echo, which gives `null`.

```bash
curl http://minicar.local/api/distance     # {"distance_mm": 532}
```

### Light sensor

The two photoresistors on the head form a voltage divider into GPIO33. The output depends only on
the ratio of their resistances, so it shows which side is brighter, not how bright the room is.
`balance` is −100…100: 0 = even, negative = brighter on the left, positive = brighter on the right
(seen from behind the car). The two photoresistors aren't identical: in even light this car reads
about −11, and a phone torch from one side gives about ±40.

```bash
curl http://minicar.local/api/light        # {"voltage_mv": 1460, "balance": -11}
```

### RGB LEDs

12 WS2812 LEDs, chained on GPIO32 and driven by the RMT peripheral (bits are 0.4/0.8 µs pulses;
the whole 12-LED frame fits in RMT memory, so it's sent without interrupt refills). Order along
the chain, seen from behind the car:

```text
            front
  [1 2 3]           [4 5 6]
  [12 11 10]        [9 8 7]
            rear
```

Colours are 0–255 per channel, scaled by `brightness` (default 32, max 128: each LED draws up to
60 mA at full white). GPIO32 also carries the battery divider: for each battery reading the LED
driver releases the pin, the ADC reads it, and the driver takes it back and re-sends the colours.

```bash
curl -X POST http://minicar.local/api/leds -d '{"color": [255, 80, 0], "brightness": 64}'
curl -X POST http://minicar.local/api/leds -d '{"leds": [[255,0,0], [0,0,0], ... 12 entries]}'
curl -X POST http://minicar.local/api/leds/off
```

### IR remote

The IR receiver strips the 38 kHz carrier; the ESP32's RMT peripheral records the burst and gap
lengths, and `nec_rx` decodes NEC frames (leader + address, ~address, command, ~command, LSB
first). Bits are judged by their period (burst + gap), because the receiver reports the end of each
burst ~190 µs late. While a key is held, the remote sends a repeat code every ~108 ms; even a short
tap usually sends 1–2. `/api/ir` reports the last press: `repeats` counts the repeat codes since it
(roughly how long the key was held), and `age_ms` is the time since the last signal.

The kit's 21-key remote uses address 0x00. Commands, verified on the car (the vendor tutorial lists
the same keys with bits read in reverse order, e.g. `FF02FD` for `+`):

| Key | Command | Key | Command | Key | Command |
|---|---|---|---|---|---|
| Power | 0x45 | MENU | 0x47 | | |
| TEST | 0x44 | + | 0x40 | ↶ (back) | 0x43 |
| \|◀◀ (prev) | 0x07 | ▶ (play) | 0x15 | ▶▶\| (next) | 0x09 |
| 0 | 0x16 | – | 0x19 | C | 0x0D |
| 1 | 0x0C | 2 | 0x18 | 3 | 0x5E |
| 4 | 0x08 | 5 | 0x1C | 6 | 0x5A |
| 7 | 0x42 | 8 | 0x52 | 9 | 0x4A |

```bash
curl http://minicar.local/api/ir
# {"last": {"address": 0, "command": 64, "key": "plus", "repeats": 2, "age_ms": 830}, "presses": 12}
```

## References

- [Freenove 4WD Car Kit for ESP32](https://github.com/Freenove/Freenove_4WD_Car_Kit_for_ESP32) — vendor tutorial and Arduino sketches
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/)
