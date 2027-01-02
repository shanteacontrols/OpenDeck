include($ENV{ZENV_PROJECT_ROOT}/cmake/opendeck_library.cmake)
opendeck_library_named(opendeck_firmware_io_microphone)

target_link_libraries(opendeck_firmware_io_microphone
    PUBLIC
    opendeck_firmware_database
)

if(CONFIG_PROJECT_TARGET_SUPPORT_MICROPHONE)
    zephyr_library_sources(
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/amplitude.cpp
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/events.cpp
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/frequency.cpp
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/mapper.cpp
        ${CMAKE_CURRENT_LIST_DIR}/instance/impl/microphone.cpp
    )
endif()
