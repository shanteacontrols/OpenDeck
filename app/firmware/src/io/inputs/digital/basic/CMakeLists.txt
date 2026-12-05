include($ENV{ZENV_PROJECT_ROOT}/cmake/opendeck_library.cmake)
opendeck_library_named(opendeck_firmware_io_inputs_digital_basic)

target_link_libraries(opendeck_firmware_io_inputs_digital_basic
    PUBLIC
    opendeck_firmware_util_configurable
    opendeck_firmware_database
)

if(CONFIG_PROJECT_TARGET_SUPPORT_SWITCHES)
    zephyr_library_sources(
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/basic_inputs.cpp
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/mapper.cpp
    )
endif()
