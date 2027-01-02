cmake_minimum_required(VERSION 3.28.0)
include($ENV{ZENV_PROJECT_ROOT}/cmake/opendeck_test_suite.cmake)
list(APPEND DTS_ROOT $ENV{ZENV_PROJECT_ROOT}/app)
opendeck_test_bootstrap(IMPORT_TARGET_CONFIG)
project(test)

opendeck_test_add_modules(
    opendeck_common_metadata            "app/common/src/metadata"
    opendeck_firmware_database          "app/firmware/src/database"
    opendeck_firmware_util_configurable "app/firmware/src/util/configurable"
    opendeck_firmware_io_microphone     "app/firmware/src/io/microphone"
)

target_sources(app
    PRIVATE
    amplitude_test.cpp
    events_test.cpp
    frequency_test.cpp
    gain_test.cpp
    mapper_test.cpp
    firmware_io_microphone_test.cpp
    firmware_io_microphone_capture_test.cpp
)
