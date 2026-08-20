#pragma once

#include <cstdint>
#include <span>
#include "bus/ISPIBus.hpp"
#include "common/Status.hpp"

namespace sensio {
namespace drivers {

class LIS3DH {
public:
    // Strongly typed internal register map
    enum class Register : uint8_t {
        STATUS_REG_AUX = 0x07,
        WHO_AM_I       = 0x0F,
        CTRL_REG1      = 0x20, // Data rate and axis enable
        CTRL_REG2      = 0x21, // High-pass filter
        CTRL_REG3      = 0x22, // Interrupts
        CTRL_REG4      = 0x23, // Block data update, scale, SPI mode
        CTRL_REG5      = 0x24, // FIFO enable
        OUT_X_L        = 0x28, // X-axis data (Low byte)
        OUT_X_H        = 0x29, // X-axis data (High byte)
        OUT_Y_L        = 0x2A,
        OUT_Y_H        = 0x2B,
        OUT_Z_L        = 0x2C,
        OUT_Z_H        = 0x2D,
        FIFO_CTRL_REG  = 0x2E
    };

    // Expected WHO_AM_I value for a LIS3DH
    static constexpr uint8_t EXPECTED_DEVICE_ID = 0x33;

    // SPI Read/Write bit masks (Specific to STMicroelectronics sensors)
    static constexpr uint8_t SPI_READ_MASK  = 0x80;
    static constexpr uint8_t SPI_WRITE_MASK = 0x00;
    static constexpr uint8_t SPI_MULTI_MASK = 0x40; // Auto-increment address for burst reads

    /**
     * @brief A simple struct to hold the 3-axis acceleration data
     */
    struct AxesRaw {
        int16_t x;
        int16_t y;
        int16_t z;
    };

    /**
     * @brief Constructor using Dependency Injection
     * @param bus Reference to the injected SPI bus contract
     * @param csPin The specific Chip Select GPIO pin for this sensor
     */
    explicit LIS3DH(sensio::bus::ISPIBus& bus, uint8_t csPin)
        : m_bus(bus), 
          m_csPin(csPin) {}

    // Destructor (Default)
    ~LIS3DH() = default;

    // Delete copy/move semantics to prevent hardware state corruption
    LIS3DH(const LIS3DH&) = delete;
    LIS3DH& operator=(const LIS3DH&) = delete;

    /**
     * @brief Initializes the sensor, verifies ID, and sets default power mode
     * @return sensio::Status::OK if successful
     */
    sensio::Status init();

    /**
     * @brief Reads the raw 8-bit Device ID from the sensor
     * @param[out] deviceId The variable to store the read ID
     * @return sensio::Status
     */
    sensio::Status readDeviceId(uint8_t& deviceId);

    /**
     * @brief Reads the X, Y, and Z axes in a single high-speed burst transaction
     * @param[out] data Struct to hold the retrieved axes
     * @return sensio::Status
     */
    sensio::Status readAxes(AxesRaw& data);

private:
    // Injected dependency
    sensio::bus::ISPIBus& m_bus;
    
    // The Chip Select pin assigned to this specific sensor
    const uint8_t m_csPin;
};

} // namespace drivers
} // namespace sensio