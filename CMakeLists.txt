cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32s3)
set(COMPONENTS main __pio_env)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/VERSION")
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/VERSION" PROJECT_VER LIMIT_COUNT 1)
if(TOTET_WIFI_PERF)
    if(NOT TOTET_WIFI_PERF MATCHES "^(min|none)$")
        message(FATAL_ERROR "Unknown TOTET_WIFI_PERF: ${TOTET_WIFI_PERF}")
    endif()
    string(APPEND PROJECT_VER "-perf-${TOTET_WIFI_PERF}")
endif()
if(TOTET_N16R8)
    set(SDKCONFIG_DEFAULTS "sdkconfig.defaults;sdkconfig.n16r8")
endif()
if(TOTET_N16R8 AND TOTET_WIFI_PERF STREQUAL "none")
    list(APPEND SDKCONFIG_DEFAULTS sdkconfig.vision)
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(totet_network_hub)


# ESP-DL generates its operator table in a deferred CMake step. Reuse the
# installed host Python when PlatformIO's IDF venv lacks PyYAML.
if(TARGET __idf_espressif__esp-dl)
    execute_process(COMMAND "${PYTHON}" -c "import yaml" RESULT_VARIABLE needs_yaml ERROR_QUIET)
    if(needs_yaml)
        execute_process(COMMAND py -3 -c "import sys,yaml; print(sys.executable)" OUTPUT_VARIABLE spec_python
                        OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
        idf_build_set_property(PYTHON "${spec_python}")
    endif()
endif()

