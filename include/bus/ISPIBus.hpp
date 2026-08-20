#pragma once
#include <cstdint>
#include <span>
#include "common/Status.hpp"

namespace sensio {
namespace bus {

class ISPIBus {
public:
    virtual ~ISPIBus() = default;

    // Full-duplex SPI transfer (simultaneous write/read)
    virtual Status transfer(uint8_t csPin, std::span<const uint8_t> txData, std::span<uint8_t> rxData) = 0;

    // Helper functions for SPI register operations
    virtual Status writeRegister(uint8_t csPin, uint8_t registerAddress, std::span<const uint8_t> data) = 0;
    virtual Status readRegister(uint8_t csPin, uint8_t registerAddress, std::span<uint8_t> buffer) = 0;
};

} // namespace bus
} // namespace sensio