if(NOT CONFIG_OPENDECK_RP2040_DMIC)
    return()
endif()

zephyr_include_directories(${ZEPHYR_CURRENT_MODULE_DIR}/include)
zephyr_library_amend()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(weights ${CMAKE_CURRENT_BINARY_DIR}/pdm_weights.inc)
add_custom_command(OUTPUT ${weights}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/generate_filter.py ${weights}
    DEPENDS generate_filter.py VERBATIM)
zephyr_library_include_directories(${CMAKE_CURRENT_BINARY_DIR})
add_custom_target(pdm_weights DEPENDS ${weights})
add_dependencies(${ZEPHYR_CURRENT_LIBRARY} pdm_weights)
zephyr_library_sources(capture.c)
