#pragma once
#include <gmock/gmock.h>
#include "bus/II2CBus.hpp"

namespace sensio {
namespace tests {

class MockI2CBus : public sensio::bus::II2CBus {
public:
    virtual ~MockI2CBus() = default;

    // Mocking: Status write(uint8_t deviceAddress, std::span<const uint8_t> data)
    MOCK_METHOD(sensio::Status, write, 
        (uint8_t deviceAddress, std::span<const uint8_t> data), (override));

    // Mocking: Status read(uint8_t deviceAddress, std::span<uint8_t> buffer)
    MOCK_METHOD(sensio::Status, read, 
        (uint8_t deviceAddress, std::span<uint8_t> buffer), (override));

    // Mocking: Status writeRegister(uint8_t deviceAddress, uint8_t registerAddress, std::span<const uint8_t> data)
    MOCK_METHOD(sensio::Status, writeRegister, 
        (uint8_t deviceAddress, uint8_t registerAddress, std::span<const uint8_t> data), (override));

    // Mocking: Status readRegister(uint8_t deviceAddress, uint8_t registerAddress, std::span<uint8_t> buffer)
    MOCK_METHOD(sensio::Status, readRegister, 
        (uint8_t deviceAddress, uint8_t registerAddress, std::span<uint8_t> buffer), (override));
};

} // namespace tests
} // namespace sensio