cmake_minimum_required(VERSION 3.28.0)
include($ENV{ZENV_PROJECT_ROOT}/cmake/opendeck_test_suite.cmake)
list(APPEND DTS_ROOT $ENV{ZENV_PROJECT_ROOT}/app)
opendeck_test_bootstrap()
project(test)

target_sources(app PRIVATE firmware_io_microphone_test.cpp)
