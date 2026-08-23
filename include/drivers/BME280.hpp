#pragma once

#include <cstdint>
#include <span>
#include "bus/II2CBus.hpp"
#include "time/ITimeProvider.hpp"
#include "common/Status.hpp"

namespace sensio::drivers{
class BME280 {
public:
    enum class I2CAddress : uint8_t {
        PRIMARY   = 0x76,
        SECONDARY = 0x77
    };

    enum class Register : uint8_t {
        CALIB_00_TO_25 = 0x88, // Block 1 (Temp, Press, dig_H1)
        CHIP_ID        = 0xD0,
        RESET          = 0xE0,
        CALIB_26_TO_41 = 0xE1, // Block 2 (Remaining Humidity)
        CTRL_HUM       = 0xF2,
        STATUS         = 0xF3,
        CTRL_MEAS      = 0xF4,
        CONFIG         = 0xF5,
        PRESS_MSB      = 0xF7,
        TEMP_MSB       = 0xFA,
        HUM_MSB        = 0xFD
    };

    enum class Command : uint8_t {
        RESET = 0xB6
    };

    struct Measurements {
        float temperature;
        float pressure;
        float humidity;
    };

    static constexpr uint8_t EXPECTED_CHIP_ID = 0x60;
explicit BME280(sensio::bus::II2CBus& bus, sensio::time::ITimeProvider& timeProvider,I2CAddress address = I2CAddress::PRIMARY)
        : m_bus(bus), 
          m_time(timeProvider),
          m_address(static_cast<uint8_t>(address)),
          m_tFine(0) {} // Initialize intermediate temperature variable
    

    ~BME280() = default;
    BME280(const BME280&) = delete;
    BME280& operator=(const BME280&) = delete;

    sensio::Status init();
    sensio::Status reset();
    sensio::Status readChipId(uint8_t& chipId);
    sensio::Status readMeasurements(Measurements& data);

private:
    sensio::bus::II2CBus& m_bus;
    sensio::time::ITimeProvider& m_time;

    const uint8_t m_address;

    static constexpr uint32_t RESET_WAKEUP_DELAY_MS = 2;
    static constexpr uint32_t NVM_COPY_TIMEOUT_MS = 10;
    static constexpr uint32_t NVM_POLL_DELAY_MS = 1;

    bool isNvmBusy();
    
    // Tightly packed struct to hold factory trimming parameters
protected:

     // Global variable populated by temperature calculation, required for pressure/humidity
    int32_t m_tFine; 
    struct CalibrationCoefficients {
        uint16_t dig_T1;
        int16_t  dig_T2;
        int16_t  dig_T3;
        uint16_t dig_P1;
        int16_t  dig_P2;
        int16_t  dig_P3;
        int16_t  dig_P4;
        int16_t  dig_P5;
        int16_t  dig_P6;
        int16_t  dig_P7;
        int16_t  dig_P8;
        int16_t  dig_P9;
        uint8_t  dig_H1;
        int16_t  dig_H2;
        uint8_t  dig_H3;
        int16_t  dig_H4;
        int16_t  dig_H5;
        int8_t   dig_H6;
    } m_calibData{};

    /**
     * @brief Extracts 33 bytes of calibration data over I2C and unpacks it
     */
    sensio::Status loadCalibrationData();

    // Mathematical compensation helpers
    float compensateTemperature(int32_t rawTemp);
    float compensatePressure(int32_t rawPress);
    float compensateHumidity(int32_t rawHum);
};

} // namespace sensio::drivers