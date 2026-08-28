cmake_minimum_required(VERSION 3.16)

# Pull in the ESP-IDF build system environment
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Name the compiled binary
project(hil_test_harness)