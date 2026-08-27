#pragma once

#include <cstdint>
#include <span>
#include <array>
#include "bus/II2CBus.hpp"
#include "common/Status.hpp"

namespace sensio::drivers {

/**
 * @brief SSD1306 Command Definitions
 * Strictly typed enum avoiding magic numbers in the driver implementation.
 */
enum class SSD1306Command : uint8_t {
    ControlCommand       = 0x00,
    ControlData          = 0x40,
    SetMemoryAddressing  = 0x20,
    HorizontalAddressing = 0x00,
    SetMultiplexRatio    = 0xA8,
    MultiplexRatio32     = 0x1F,
    SetComPinsConfig     = 0xDA,
    ComPins32            = 0x02,
    SetSegmentRemap      = 0xA1, // Flips display horizontally
    SetComScanDec        = 0xC8, // Flips display vertically
    DisplayOff           = 0xAE,
    DisplayOn            = 0xAF,
    SetChargePump        = 0x8D,
    ChargePumpEnable     = 0x14
};

/**
 * @brief Zero-allocation SSD1306 OLED Driver
 */
class SSD1306 {
public:
    static constexpr uint8_t I2C_ADDRESS = 0x3C;
    static constexpr size_t FRAMEBUFFER_SIZE = 512; // 128 * 32 / 8

    /**
     * @brief Constructs the driver with an injected I2C bus dependency.
     * @param i2c_bus Reference to hardware-abstracted I2C bus.
     */
    explicit SSD1306(sensio::bus::II2CBus& i2c_bus);

    /**
     * @brief Initializes the display with the necessary boot sequence.
     * @return sensio::Status
     */
    sensio::Status init();

    /**
     * @brief Transmits the internal framebuffer to the display over I2C.
     * @return sensio::Status
     */
    sensio::Status update();

    /**
     * @brief Retrieves a span of the framebuffer for drawing operations.
     * @return std::span<uint8_t> bounds-safe reference to the framebuffer.
     */
    std::span<uint8_t> getFramebuffer();

private:
    sensio::bus::II2CBus& i2c_bus_;
    
    // Fixed stack/statically-allocated framebuffer (Zero heap allocation)
    std::array<uint8_t, FRAMEBUFFER_SIZE> framebuffer_{};
};

} // namespace sensio::drivers