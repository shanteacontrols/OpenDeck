cmake_minimum_required(VERSION 3.28.0)
include($ENV{ZENV_PROJECT_ROOT}/cmake/opendeck_test_suite.cmake)
opendeck_test_bootstrap(
    COMPILE_DEFINITIONS
    BOOTLOADER_TEST_FLASH_SECTOR_SIZE=256
)
project(test)

opendeck_test_add_modules(
    opendeck_common_metadata                     "app/common/src/metadata"
    opendeck_common_dfu_upload                   "app/common/src/dfu/upload"
    opendeck_common_dfu_writer                   "app/common/src/dfu/writer"
    opendeck_common_dfu_dfu_stream_parser        "app/common/src/dfu/dfu_stream_parser"
    opendeck_bootloader_dfu_direct_update_writer "app/bootloader/src/dfu/direct_update_writer"
    opendeck_bootloader_protocols_websockets     "app/bootloader/src/protocols/websockets"
)

target_sources(app
    PRIVATE
    bootloader_protocols_websockets_test.cpp
)

target_link_libraries(app
    PUBLIC
    zlibs_utils_misc
    zlibs_utils_threads
)
