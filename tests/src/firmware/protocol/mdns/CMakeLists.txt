cmake_minimum_required(VERSION 3.28.0)
include($ENV{ZENV_PROJECT_ROOT}/cmake/opendeck_test_suite.cmake)
opendeck_test_bootstrap()
project(test)

opendeck_test_add_modules(
    opendeck_common_mcu                 "app/common/src/mcu"
    opendeck_firmware_database          "app/firmware/src/database"
    opendeck_firmware_util_configurable "app/firmware/src/util/configurable"
    opendeck_common_metadata            "app/common/src/metadata"
    opendeck_firmware_protocol_mdns     "app/firmware/src/protocol/mdns"
)

target_sources(app
    PRIVATE
    alias_test.cpp
    firmware_protocol_mdns_test.cpp
    peers_test.cpp
    # Exercise the firmware's HTTP callback with the test mDNS backend.
    $ENV{ZENV_PROJECT_ROOT}/app/firmware/src/protocol/mdns/http/devices.cpp
)

zephyr_linker_sources(SECTIONS $ENV{ZENV_PROJECT_ROOT}/app/firmware/src/protocol/websockets/sections-rom.ld)
