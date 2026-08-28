#include "hil_serial.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h" // NEW: Required for I2C hardware setup

extern void hil_poll_serial(); 

// NEW: Initialize the I2C Master peripheral
void hil_i2c_init() {
    i2c_config_t i2c_conf = {};
    i2c_conf.mode = I2C_MODE_MASTER;
    // Standard ESP32 I2C pins. Change these if your board uses different ones.
    i2c_conf.sda_io_num = GPIO_NUM_21; 
    i2c_conf.scl_io_num = GPIO_NUM_22; 
    i2c_conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    i2c_conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    i2c_conf.master.clk_speed = 400000; // 400kHz Fast Mode

    i2c_param_config(I2C_NUM_0, &i2c_conf);
    i2c_driver_install(I2C_NUM_0, i2c_conf.mode, 0, 0, 0);
}

extern "C" void app_main(void) {
    // 1. Initialize the Hardware
    hil_serial_init();
    hil_i2c_init(); 
    
    // 2. Main execution loop
    while (true) {
        hil_poll_serial();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}