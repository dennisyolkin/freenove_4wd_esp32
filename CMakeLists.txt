# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.22)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# The firmware version is the build time, e.g. 20261228-0052. CMake sets it when it configures the
# project, so it must do that again whenever the code has changed. Without changes, nothing is rebuilt.
string(TIMESTAMP PROJECT_VER "%Y%m%d-%H%M")
file(GLOB_RECURSE VERSIONED_FILES
    "${CMAKE_CURRENT_LIST_DIR}/main/*"
    "${CMAKE_CURRENT_LIST_DIR}/components/*"
    "${CMAKE_CURRENT_LIST_DIR}/web/src/*"
    "${CMAKE_CURRENT_LIST_DIR}/web/index.html"
    "${CMAKE_CURRENT_LIST_DIR}/web/package-lock.json"
    "${CMAKE_CURRENT_LIST_DIR}/web/vite.config.ts")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${VERSIONED_FILES})

project(freenove_4wd_esp32)
