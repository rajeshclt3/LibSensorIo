#pragma once

#include <cstdint>
#include <span>
#include "bus/II2CBus.hpp"
#include "common/Status.hpp"

namespace sensio {
namespace drivers {

class BME280 {
public:
    // Strictly typed I2C addresses (BME280 allows two based on the SDO pin)
    enum class I2CAddress : uint8_t {
        PRIMARY   = 0x76,
        SECONDARY = 0x77
    };

    // Strongly typed internal register map (No magic numbers allowed)
    enum class Register : uint8_t {
        CHIP_ID      = 0xD0,
        RESET        = 0xE0,
        CTRL_HUM     = 0xF2,
        STATUS       = 0xF3,
        CTRL_MEAS    = 0xF4,
        CONFIG       = 0xF5,
        PRESS_MSB    = 0xF7,
        TEMP_MSB     = 0xFA,
        HUM_MSB      = 0xFD
    };

    // A struct to hold the final, human-readable environmental data  
    struct Measurements {
        float temperature; // In degrees Celsius
        float pressure;    // In Hectopascals (hPa)
        float humidity;    // In % Relative Humidity
    };

    // Expected chip ID for a BME280
    static constexpr uint8_t EXPECTED_CHIP_ID = 0x60;

    /**
     * @brief Constructor using Dependency Injection
     * @param bus Reference to the injected I2C bus contract
     * @param address The hardware address of this specific sensor
     */
    explicit BME280(sensio::bus::II2CBus& bus, I2CAddress address = I2CAddress::PRIMARY)
        : m_bus(bus), 
          m_address(static_cast<uint8_t>(address)) {}

    // Destructor (Default)
    ~BME280() = default;

    // Delete copy/move semantics to prevent accidental duplication of hardware state
    BME280(const BME280&) = delete;
    BME280& operator=(const BME280&) = delete;

    /**
     * @brief Initializes the sensor and verifies communication
     * @return sensio::Status::OK if successful and Chip ID matches
     */
    sensio::Status init();

    /**
     * @brief Triggers a soft reset of the sensor
     * @return sensio::Status
     */
    sensio::Status reset();

    /**
     * @brief Reads the raw 8-bit Chip ID from the sensor
     * @param[out] chipId The variable to store the read ID
     * @return sensio::Status
     */
    sensio::Status readChipId(uint8_t& chipId);

    /**
     * @brief Reads the raw sensor data and applies compensation math
     * @param[out] data Struct to hold the final calculated values
     * @return sensio::Status
     */
    sensio::Status readMeasurements(Measurements& data);

private:
    // The injected dependency. We use a reference to guarantee it exists 
    // and to strictly avoid dynamic memory (pointers/new/shared_ptr).
    sensio::bus::II2CBus& m_bus;
    
    // The configured address for this sensor instance
    const uint8_t m_address;
};

} // namespace drivers
} // namespace sensio