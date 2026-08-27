cmake_minimum_required(VERSION 3.16)

# Register the platform component containing Esp32I2cMaster and SSD1306
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../platform/esp_idf")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(ssd1306_demo)