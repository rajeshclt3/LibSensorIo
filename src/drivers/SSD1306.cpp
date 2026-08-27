#include "drivers/SSD1306.hpp"
#include <algorithm>

namespace sensio::drivers {

SSD1306::SSD1306(sensio::bus::II2CBus& i2c_bus)
    : i2c_bus_(i2c_bus) {
    framebuffer_.fill(0x00);
}

sensio::Status SSD1306::init() {
    const std::array<uint8_t, 13> init_sequence = {
        static_cast<uint8_t>(SSD1306Command::ControlCommand),
        static_cast<uint8_t>(SSD1306Command::DisplayOff),
        
        // 1. Set Memory Addressing to Horizontal (Crucial for 512-byte continuous writes)
        static_cast<uint8_t>(SSD1306Command::SetMemoryAddressing),
        static_cast<uint8_t>(SSD1306Command::HorizontalAddressing),
        
        // 2. Set Mux Ratio to 32 rows
        static_cast<uint8_t>(SSD1306Command::SetMultiplexRatio),
        static_cast<uint8_t>(SSD1306Command::MultiplexRatio32), 
        
        // 3. Set COM Pins to 32-row hardware configuration (Fixes the static grid)
        static_cast<uint8_t>(SSD1306Command::SetComPinsConfig),
        static_cast<uint8_t>(SSD1306Command::ComPins32),
        
        // Optional but recommended: Orient the display correctly based on standard modules
        static_cast<uint8_t>(SSD1306Command::SetSegmentRemap),
        static_cast<uint8_t>(SSD1306Command::SetComScanDec),

        // Enable charge pump and turn on
        static_cast<uint8_t>(SSD1306Command::SetChargePump),
        static_cast<uint8_t>(SSD1306Command::ChargePumpEnable),
        static_cast<uint8_t>(SSD1306Command::DisplayOn)
    };

    return i2c_bus_.write(I2C_ADDRESS, std::span<const uint8_t>(init_sequence));
}

sensio::Status SSD1306::update() {
    // Stack-allocated transmission buffer to hold control byte + framebuffer.
    // 513 bytes easily fits into most embedded stacks, fulfilling the zero-heap rule.
    std::array<uint8_t, FRAMEBUFFER_SIZE + 1> tx_buffer{};
    
    // Control byte indicating subsequent data is display RAM data
    tx_buffer[0] = static_cast<uint8_t>(SSD1306Command::ControlData);

    // Copy framebuffer payload into the transmission array
    std::copy(framebuffer_.begin(), framebuffer_.end(), tx_buffer.begin() + 1);

    // Blast out over the injected I2C interface via span
    return i2c_bus_.write(I2C_ADDRESS, std::span<const uint8_t>(tx_buffer));
}

std::span<uint8_t> SSD1306::getFramebuffer() {
    return std::span<uint8_t>(framebuffer_);
}

} // namespace sensio::drivers