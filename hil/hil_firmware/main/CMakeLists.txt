# 1. Gather all source files
# We use relative paths to pull files from our custom HIL architecture 
# and the main repository's src/ directory.
set(HIL_SOURCES
    "../targets/esp32/main.cpp"
    "../core/command_parser.cpp"
    "../core/test_runner.cpp"
    "../sensor_handlers/ssd1306_handler.cpp"
    
    # The production driver being tested!
    "../../../src/drivers/SSD1306.cpp"
    "../../../platform/esp_idf/Esp32I2cMaster.cpp"
    "../../../platform/esp_idf/Esp32UartMaster.cpp"
)

# 2. Gather all header directories
# This ensures #include "ssd1306_driver.h" and #include "hil_serial.h" work everywhere
set(HIL_INCLUDES
    "../core"
    "../targets/esp32"
    "../sensor_handlers"
    "../../../include/drivers"
    "../../../include/bus"
    "../../../include"
    "../../../platform/esp_idf"
)

# 3. Register everything into the ESP-IDF build system
idf_component_register(
    SRCS ${HIL_SOURCES}
    INCLUDE_DIRS ${HIL_INCLUDES}
    REQUIRES driver esp_driver_uart
)