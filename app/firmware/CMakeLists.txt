add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../common/src/metadata ${CMAKE_CURRENT_BINARY_DIR}/metadata)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../common/src/signaling ${CMAKE_CURRENT_BINARY_DIR}/signaling_common)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../common/src/mcu ${CMAKE_CURRENT_BINARY_DIR}/mcu)
add_subdirectory(src/database)
add_subdirectory(src/util/configurable)
add_subdirectory(src/util/cinfo)
add_subdirectory(src/system)

set(OPENDECK_FIRMWARE_LIBS
    opendeck_common_metadata
    opendeck_common_signaling
    opendeck_common_mcu
    opendeck_firmware_database
    opendeck_firmware_util_configurable
    opendeck_firmware_util_cinfo
    opendeck_firmware_system
)

if(CONFIG_PROJECT_TARGET_SUPPORT_SWITCHES)
    add_subdirectory(src/io/inputs/digital/basic)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_inputs_digital_basic)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_ENCODERS)
    add_subdirectory(src/io/inputs/digital/encoders)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_inputs_digital_encoders)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_DIGITAL_INPUTS)
    add_subdirectory(src/io/inputs/digital)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_inputs_digital)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_ADC)
    add_subdirectory(src/io/inputs/analog)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_inputs_analog)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_BASIC_OUTPUTS)
    add_subdirectory(src/io/outputs/digital/basic)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_outputs_digital_basic)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_STRIPS)
    add_subdirectory(src/io/outputs/strips)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_outputs_strips)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_TOUCHSCREEN)
    add_subdirectory(src/io/touchscreen)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_touchscreen)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_I2C)
    add_subdirectory(src/io/i2c)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_i2c)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_MICROPHONE)
    add_subdirectory(src/io/microphone)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_microphone)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_TRAFFIC_INDICATORS)
    add_subdirectory(src/io/indicators)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_io_indicators)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_MIDI)
    add_subdirectory(src/protocol/midi)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_protocol_midi)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_OSC)
    add_subdirectory(src/protocol/osc)
    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_protocol_osc)
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_WEBSOCKETS)
    add_subdirectory(src/protocol/websockets)

    list(APPEND OPENDECK_FIRMWARE_LIBS
        opendeck_firmware_protocol_websockets
    )
endif()

if(CONFIG_PROJECT_TARGET_SUPPORT_MDNS)
    add_subdirectory(src/protocol/mdns)

    list(APPEND OPENDECK_FIRMWARE_LIBS opendeck_firmware_protocol_mdns)
endif()

target_sources(app
    PRIVATE
    src/main.cpp
)

target_link_libraries(app
    PRIVATE
    ${OPENDECK_FIRMWARE_LIBS}
)
