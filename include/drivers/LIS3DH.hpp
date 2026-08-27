#pragma once

#include <cstdint>
#include <span>
#include "bus/ISPIBus.hpp"
#include "common/Status.hpp"
#include "time/ITimeProvider.hpp"

namespace sensio :: drivers{
class LIS3DH {
public:
    // Strongly typed register map
    enum class Register : uint8_t {
        WHO_AM_I      = 0x0F,
        CTRL_REG1     = 0x20,
        CTRL_REG3     = 0x22, // Interrupt control
        CTRL_REG4     = 0x23,
        CTRL_REG5     = 0x24, // FIFO control
        STATUS_REG    = 0x27,
        OUT_X_L       = 0x28,
        OUT_X_H       = 0x29,
        OUT_Y_L       = 0x2A,
        OUT_Y_H       = 0x2B,
        OUT_Z_L       = 0x2C,
        OUT_Z_H       = 0x2D,
        FIFO_CTRL_REG = 0x2E  // FIFO configuration
    };

    // Strongly typed configuration masks
    enum class CtrlReg1Config : uint8_t {
        POWER_DOWN       = 0x00,
        ODR_100HZ_XYZ_EN = 0x57  // 100Hz Data Rate, X/Y/Z axes enabled
    };

    enum class CtrlReg3Config : uint8_t {
        INT1_WATERMARK_ENABLE = 0x04 // Route Watermark (WTM) interrupt to INT1 pin
    };

    enum class CtrlReg4Config : uint8_t {
        NORMAL_MODE           = 0x00,
        BDU_ENABLE_HR_DISABLE = 0x80  // Block Data Update ON, High Res OFF (10-bit mode)
    };

    enum class CtrlReg5Config : uint8_t {
        FIFO_ENABLE = 0x40 // Enable FIFO memory
    };

    enum class FifoMode : uint8_t {
        BYPASS      = 0x00,
        FIFO_MODE   = 0x40, // Collects data then stops
        STREAM_MODE = 0x80  // Continuous ring buffer
    };

    enum class InterruptPin : uint8_t {
        NONE,
        INT1,
        INT2
    };

    struct InterruptConfig {
        bool enableWatermark    = false;
        bool enableOverrun      = false;
        bool enableDataReady    = false;
        InterruptPin routingPin = InterruptPin::NONE;
    };

    struct AxesRaw {
        int16_t x;
        int16_t y;
        int16_t z;
    };

    struct Acceleration {
        float x;
        float y;
        float z;
    };

    // Hardware constants for Normal Mode (10-bit) at ±2g range
    static constexpr float SENSITIVITY_2G_NORMAL_MG = 4.0f; // 4 mg per LSB
    static constexpr float GRAVITY_EARTH = 9.80665f;        // 1g in m/s^2

    static constexpr uint8_t EXPECTED_DEVICE_ID = 0x33;
    static constexpr uint8_t WATERMARK_MASK = 0x1F; // Maximum 32 levels (0-31)
    static constexpr uint8_t MAX_WATERMARK = 31;
    static constexpr size_t  MAX_FIFO_SAMPLES = 32; // The physical limit of the LIS3DH
    static constexpr size_t  BYTES_PER_SAMPLE = 6;  // 2 bytes each for X, Y, Z
    static constexpr size_t  MAX_FIFO_BYTES   = MAX_FIFO_SAMPLES * BYTES_PER_SAMPLE;

    // Dependency injection via pure virtual interface
    LIS3DH(sensio::bus::ISPIBus& bus, sensio::time::ITimeProvider& timeProvider, uint8_t csPin)
        : m_bus(bus), m_time(timeProvider), m_csPin(csPin) {}

    sensio::Status init();
    sensio::Status readDeviceId(uint8_t& deviceId);
    sensio::Status readAxes(AxesRaw& data);
    sensio::Status configureFifo(uint8_t watermarkLevel);
    sensio::Status readFifoBurst(std::span<AxesRaw> dataBuffer); // Renamed for clarity
    sensio::Status enableFIFO(FifoMode mode, uint8_t watermarkLevel);
    sensio::Status configureInterrupts(const InterruptConfig& config);


    Acceleration getAcceleration(const AxesRaw& rawData) const;

private:
    sensio::bus::ISPIBus& m_bus;
    sensio::time::ITimeProvider& m_time;
    const uint8_t m_csPin;

    // SPI Command Masks for LIS3DH
    static constexpr uint8_t SPI_READ_MASK  = 0x80;
    static constexpr uint8_t SPI_MULTI_MASK = 0x40;
    static constexpr uint8_t SPI_WRITE_MASK = 0x00;

    // Internal bus wrappers enforcing automatic bitmasking
    sensio::Status readRegisters(Register reg, std::span<uint8_t> data);
    sensio::Status writeRegister(Register reg, std::span<const uint8_t> data);
};

} // namespace sensio::drivers