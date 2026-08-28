#include "Esp32UartMaster.hpp" // NEW: Your OOP UART wrapper
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"

// The polling loop now expects the injected interface
extern void hil_poll_serial(sensio::bus::IUARTBus& uart_bus);

// Legacy I2C hardware initialization for the test harness
void hil_i2c_init() {
    i2c_config_t i2c_conf = {};
    i2c_conf.mode = I2C_MODE_MASTER;
    i2c_conf.sda_io_num = GPIO_NUM_21; 
    i2c_conf.scl_io_num = GPIO_NUM_22; 
    i2c_conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    i2c_conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    i2c_conf.master.clk_speed = 400000;

    i2c_param_config(I2C_NUM_0, &i2c_conf);
    i2c_driver_install(I2C_NUM_0, i2c_conf.mode, 0, 0, 0);
}

extern "C" void app_main(void) {
    // 1. Initialize the I2C Hardware
    hil_i2c_init(); 
    
    // 2. Instantiate the OOP UART driver (Port 0, 115200 baud, 256-byte RX buffer)
    sensio::platform::espidf::Esp32UartMaster hil_uart(UART_NUM_0, 115200, 256);
    
    // 3. Main execution loop
    while (true) {
        // Pass the UART object into the polling loop via dependency injection
        hil_poll_serial(hil_uart);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}