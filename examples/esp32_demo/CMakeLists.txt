cmake_minimum_required(VERSION 3.16)

# Include core ESP-IDF build logic
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Tell ESP-IDF where to find the custom Sensio component
list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../platform/esp_idf")

project(esp32_sensio_demo)