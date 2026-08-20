#pragma once
#include <cstdint>
#include <span>
#include "common/Status.hpp"

namespace sensio {
namespace bus {

class II2CBus {
public:
    virtual ~II2CBus() = default;

    // Standard raw I2C write/read
    virtual Status write(uint8_t deviceAddress, std::span<const uint8_t> data) = 0;
    virtual Status read(uint8_t deviceAddress, std::span<uint8_t> buffer) = 0;

    // Helper functions for common sensor register operations
    virtual Status writeRegister(uint8_t deviceAddress, uint8_t registerAddress, std::span<const uint8_t> data) = 0;
    virtual Status readRegister(uint8_t deviceAddress, uint8_t registerAddress, std::span<uint8_t> buffer) = 0;
};

} // namespace bus
} // namespace sensio