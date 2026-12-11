idf_component_register(SRCS "main.c"
                            "wifi.c"
                            "discovery.c"
                            "http_server.c"
                            "http_util.c"
                            "api_status.c"
                            "web_ui.c"
                            "i2c_bus.c"
                            "api_i2c.c"
                            "motors.c"
                            "api_motors.c"
                            "servos.c"
                            "api_servos.c"
                            "line_sensor.c"
                            "api_line.c"
                            "led_matrix.c"
                            "api_matrix.c"
                       INCLUDE_DIRS "."
                       # ESP-IDF components used by this one
                       # (espressif/mdns and espressif/cjson come from idf_component.yml)
                       PRIV_REQUIRES esp_wifi esp_netif esp_event nvs_flash lwip
                                     esp_http_server esp_timer esp_app_format app_update
                                     esp_driver_i2c pca9685 pcf8574 ht16k33)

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

# 3. Embed into the app. Exposes _binary_index_html_gz_start/_end (see web_ui.c).
target_add_binary_data(${COMPONENT_LIB} "${WEB_BUNDLE}" BINARY DEPENDS web_ui_bundle)
