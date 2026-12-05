include($ENV{ZENV_PROJECT_ROOT}/cmake/opendeck_library.cmake)
opendeck_library_named(opendeck_firmware_io_inputs_analog)

target_link_libraries(opendeck_firmware_io_inputs_analog
    PUBLIC
    opendeck_firmware_util_configurable
    opendeck_firmware_database
)

if(CONFIG_PROJECT_TARGET_SUPPORT_ADC)
    zephyr_library_sources(
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/analog.cpp
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/mapper.cpp
    )
endif()
