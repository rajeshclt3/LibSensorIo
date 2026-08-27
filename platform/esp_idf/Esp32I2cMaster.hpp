// platform/esp_idf/Esp32I2cMaster.hpp
#pragma once

#include "bus/II2CBus.hpp"
#include <driver/i2c.h>
#include <array>

namespace sensio::platform::espidf {

class Esp32I2cMaster final : public sensio::bus::II2CBus {
public:
    enum class Port : uint8_t {
        I2C_0 = I2C_NUM_0,
        I2C_1 = I2C_NUM_1
    };

    explicit Esp32I2cMaster(Port port, uint32_t timeoutMs = 1000);
    ~Esp32I2cMaster() override = default;

    // Prevent copies to avoid hardware resource contention
    Esp32I2cMaster(const Esp32I2cMaster&) = delete;
    Esp32I2cMaster& operator=(const Esp32I2cMaster&) = delete;

    Status write(uint8_t deviceAddress, std::span<const uint8_t> data) override;
    Status read(uint8_t deviceAddress, std::span<uint8_t> buffer) override;
    Status writeRegister(uint8_t deviceAddress, uint8_t registerAddress, std::span<const uint8_t> data) override;
    Status readRegister(uint8_t deviceAddress, uint8_t registerAddress, std::span<uint8_t> buffer) override;

private:
    i2c_port_t m_port;
    TickType_t m_timeoutTicks;
    
    // Fixed buffer for stack allocation during writeRegister
    static constexpr size_t MAX_WRITE_BUFFER = 64; 
};

} // namespace sensio::platform::espidf