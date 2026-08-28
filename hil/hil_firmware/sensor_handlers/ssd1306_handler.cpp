#include "drivers/SSD1306.hpp"
#include "Esp32I2cMaster.hpp" // Pull in your concrete ESP32 implementation
#include "hil_serial.h" 
#include <string.h>

// 1. Instantiate the concrete ESP32 I2C bus wrapper using I2C_NUM_0[cite: 4]
sensio::platform::espidf::Esp32I2cMaster i2c_bus(sensio::platform::espidf::Esp32I2cMaster::Port::I2C_0);

// 2. Inject the bus reference into the SSD1306 driver
sensio::drivers::SSD1306 display(i2c_bus);

void execute_ssd1306_action(char* action_and_payload) {
    char* action = strtok(action_and_payload, ":");
    char* payload = strtok(NULL, ":");

    if (action == nullptr) {
        hil_serial_print("ERR:MALFORMED_COMMAND\n");
        return;
    }

    if (strcmp(action, "INIT") == 0) {
        sensio::Status status = display.init();
        
        if (status == sensio::Status::OK) { 
            hil_serial_print("OK\n");
        } else {
            hil_serial_print("ERR:I2C_INIT_FAILED\n");
        }
    }
    else if (strcmp(action, "DRAW_TEXT") == 0) {
        auto buffer = display.getFramebuffer();
        
        for (auto& byte : buffer) {
            byte = 0xFF; 
        }
        
        sensio::Status status = display.update(); 
        
        if (status == sensio::Status::OK) {
            hil_serial_print("OK\n");
        } else {
            hil_serial_print("ERR:I2C_WRITE_FAILED\n");
        }
    }
    else {
        hil_serial_print("ERR:UNKNOWN_ACTION\n");
    }
}