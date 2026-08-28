#include "drivers/SSD1306.hpp"
#include "Esp32I2cMaster.hpp" // Pull in your concrete ESP32 implementation
#include "bus/IUARTBus.hpp"   // NEW: Pull in the pure virtual UART interface
#include <cstring>

// 1. Instantiate the concrete ESP32 I2C bus wrapper using I2C_NUM_0[cite: 4]
sensio::platform::espidf::Esp32I2cMaster i2c_bus(sensio::platform::espidf::Esp32I2cMaster::Port::I2C_0);

// 2. Inject the bus reference into the SSD1306 driver
sensio::drivers::SSD1306 display(i2c_bus);

// 3. Update signature to accept the injected UART bus
void execute_ssd1306_action(char* action_and_payload, sensio::bus::IUARTBus& uart_bus) {
    char* action = std::strtok(action_and_payload, ":");
    char* payload = std::strtok(nullptr, ":");

    // Fix the warning: explicitly tell the compiler we are ignoring the payload for now
    (void)payload; 

    if (action == nullptr) {
        // Use the injected object instead of the global C function
        uart_bus.print("ERR:MALFORMED_COMMAND\n");
        return;
    }

    if (std::strcmp(action, "INIT") == 0) {
        sensio::Status status = display.init();
         
        if (status == sensio::Status::OK) { 
            uart_bus.print("OK\n");
        } else {
            uart_bus.print("ERR:I2C_INIT_FAILED\n");
        }
    }
    else if (std::strcmp(action, "DRAW_TEXT") == 0) {
        auto buffer = display.getFramebuffer();
        
        for (auto& byte : buffer) {
            byte = 0xFF; 
        }
        
        sensio::Status status = display.update(); 
        
        if (status == sensio::Status::OK) {
            uart_bus.print("OK\n");
        } else {
            uart_bus.print("ERR:I2C_WRITE_FAILED\n");
        }
    }
    else {
        uart_bus.print("ERR:UNKNOWN_ACTION\n");
    }
}