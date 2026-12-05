cmake_minimum_required(VERSION 3.28.0)
include($ENV{ZENV_PROJECT_ROOT}/cmake/opendeck_test_suite.cmake)
opendeck_test_bootstrap(IMPORT_TARGET_CONFIG)

opendeck_test_add_modules(
    opendeck_common_metadata                     "app/common/src/metadata"
    opendeck_firmware_database                   "app/firmware/src/database"
    opendeck_firmware_util_configurable          "app/firmware/src/util/configurable"
    opendeck_firmware_io_inputs_digital_basic    "app/firmware/src/io/inputs/digital/basic"
    opendeck_firmware_io_inputs_digital_encoders "app/firmware/src/io/inputs/digital/encoders"
)

target_sources(app
    PRIVATE
    basic/firmware_io_inputs_digital_basic_test.cpp
    encoders/firmware_io_inputs_digital_encoders_test.cpp
    encoders/firmware_io_inputs_digital_encoders_filter_test.cpp
)
