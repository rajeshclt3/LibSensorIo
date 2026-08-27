// examples/esp32_demo/main/main.cpp
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"

// 1. Include our concrete platform wrapper
#include "Esp32I2cMaster.hpp"

// 2. Include the pure C++ sensor driver (Assuming this exists)
// #include "drivers/BME280.hpp"

static const char* TAG = "SensioDemo";

// Standard ESP32 I2C Pins (Adjust for your specific board if needed)
// Use the proper gpio_num_t enum provided by ESP-IDF
constexpr gpio_num_t I2C_MASTER_SDA_IO = GPIO_NUM_21;      
constexpr gpio_num_t I2C_MASTER_SCL_IO = GPIO_NUM_22;
     
constexpr auto I2C_MASTER_NUM   = I2C_NUM_0; 
constexpr uint32_t I2C_FREQ_HZ  = 400000;  

// ESP-IDF requires the entry point to have C linkage
extern "C" void app_main(void) {
    ESP_LOGI(TAG, "Initializing Native I2C Driver...");

    // --- STEP 1: VENDOR HARDWARE SETUP (Strictly ESP-IDF C API) ---
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = I2C_MASTER_SDA_IO;
    conf.scl_io_num = I2C_MASTER_SCL_IO;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = I2C_FREQ_HZ;

    ESP_ERROR_CHECK(i2c_param_config(I2C_MASTER_NUM, &conf));
    ESP_ERROR_CHECK(i2c_driver_install(I2C_MASTER_NUM, conf.mode, 0, 0, 0));
    
    ESP_LOGI(TAG, "I2C Hardware Initialized.");

    // --- STEP 2: DEPENDENCY INJECTION (Bridging C to pure C++) ---
    
    // Instantiate the wrapper on the stack (No dynamic allocation)
    sensio::platform::espidf::Esp32I2cMaster i2cBus(
        sensio::platform::espidf::Esp32I2cMaster::Port::I2C_0, 
        1000 // Timeout in milliseconds
    );

    // Pass the wrapper into the sensor class. 
    // The BME280 class only sees 'II2CBus' and remains completely ignorant of ESP-IDF.
    // sensio::BME280 bme280(i2cBus); 
    
    // if (bme280.init() != sensio::Status::OK) {
    //     ESP_LOGE(TAG, "Failed to communicate with BME280!");
    // }

    // --- STEP 3: MAIN APPLICATION LOOP ---
    while (true) {
        // float temp = bme280.readTemperature();
        // ESP_LOGI(TAG, "Temperature: %.2f C", temp);
        
        ESP_LOGI(TAG, "Sensio Core Running...");
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}