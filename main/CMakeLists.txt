idf_component_register(SRCS "main.c"
                            # net/: connectivity
                            "net/wifi.c"
                            "net/discovery.c"
                            # http/: web server plumbing
                            "http/http_server.c"
                            "http/http_util.c"
                            "http/web_ui.c"
                            # hardware/: this car's devices, built on the drivers in components/
                            "hardware/i2c_bus.c"
                            "hardware/motors.c"
                            "hardware/servos.c"
                            "hardware/line_sensor.c"
                            "hardware/led_matrix.c"
                            "hardware/buzzer.c"
                            "hardware/adc1.c"
                            "hardware/battery.c"
                            "hardware/battery_monitor.c"
                            "hardware/ultrasonic.c"
                            "hardware/distance_monitor.c"
                            "hardware/ir_remote.c"
                            "hardware/light_sensor.c"
                            "hardware/leds.c"
                            "hardware/camera.c"
                            # control/: decides what the car does
                            "control/remote_control.c"
                            # system/: the firmware itself
                            "system/firmware_update.c"
                            # api/: one file per REST resource
                            "api/api_status.c"
                            "api/api_system.c"
                            "api/api_crash.c"
                            "api/api_firmware.c"
                            "api/api_i2c.c"
                            "api/api_motors.c"
                            "api/api_drive.c"
                            "api/api_servos.c"
                            "api/api_line.c"
                            "api/api_matrix.c"
                            "api/api_buzzer.c"
                            "api/api_distance.c"
                            "api/api_ir.c"
                            "api/api_light.c"
                            "api/api_leds.c"
                            "api/api_camera.c"
                            "api/api_camera_snapshot.c"
                            "api/api_camera_stream.c"
                       # Includes are written from main/: #include "hardware/motors.h"
                       INCLUDE_DIRS "."
                       # ESP-IDF components used by this one
                       # (espressif/mdns, espressif/cjson and espressif/esp32-camera come from idf_component.yml)
                       PRIV_REQUIRES esp_wifi esp_netif esp_event nvs_flash lwip
                                     esp_http_server esp_timer esp_app_format app_update
                                     bootloader_support esp_partition espcoredump esp_psram spi_flash
                                     esp_driver_i2c esp_driver_ledc esp_adc pca9685 pcf8574 ht16k33 hcsr04 nec_rx ws2812)

# -----------------------------------------------------------------------------
# Web UI: build web/ with npm and embed the gzipped result into the firmware.
# Runs as part of `idf.py build`; each step only re-runs when its inputs change.
# -----------------------------------------------------------------------------
set(WEB_DIR "${CMAKE_CURRENT_LIST_DIR}/../web")
set(WEB_OUT_DIR "${CMAKE_BINARY_DIR}/web")
set(WEB_BUNDLE "${WEB_OUT_DIR}/index.html.gz")

find_program(NPM npm)
if(NOT NPM)
    message(FATAL_ERROR "npm not found: install Node.js to build the web UI (see README.md)")
endif()

# 1. Install dependencies — only when package-lock.json changes.
#    npm ci (re)creates node_modules/.package-lock.json, which serves as the "done" marker.
set(WEB_DEPS_STAMP "${WEB_DIR}/node_modules/.package-lock.json")
add_custom_command(
    OUTPUT "${WEB_DEPS_STAMP}"
    COMMAND "${NPM}" ci --no-audit --no-fund
    WORKING_DIRECTORY "${WEB_DIR}"
    DEPENDS "${WEB_DIR}/package-lock.json"
    COMMENT "Installing web UI dependencies (npm ci)"
    VERBATIM)

# 2. Type-check and bundle — only when a source or config file changes.
#    CONFIGURE_DEPENDS re-runs the glob on each build, so new files are picked up too.
file(GLOB_RECURSE WEB_SOURCES CONFIGURE_DEPENDS "${WEB_DIR}/src/*")
list(APPEND WEB_SOURCES
    "${WEB_DIR}/index.html"
    "${WEB_DIR}/package.json"
    "${WEB_DIR}/vite.config.ts"
    "${WEB_DIR}/tsconfig.json"
    "${WEB_DIR}/tsconfig.app.json"
    "${WEB_DIR}/tsconfig.node.json")

add_custom_command(
    OUTPUT "${WEB_BUNDLE}"
    COMMAND "${NPM}" run build -- --outDir "${WEB_OUT_DIR}" --emptyOutDir
    WORKING_DIRECTORY "${WEB_DIR}"
    DEPENDS ${WEB_SOURCES} "${WEB_DEPS_STAMP}"
    COMMENT "Building web UI (tsc + vite)"
    VERBATIM)
add_custom_target(web_ui_bundle DEPENDS "${WEB_BUNDLE}")

# 3. Embed into the app. Exposes _binary_index_html_gz_start/_end (see http/web_ui.c).
target_add_binary_data(${COMPONENT_LIB} "${WEB_BUNDLE}" BINARY DEPENDS web_ui_bundle)
