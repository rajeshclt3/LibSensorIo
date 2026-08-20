#pragma once
#include <gmock/gmock.h>
#include "bus/ISPIBus.hpp"

namespace sensio {
namespace tests {

class MockSPIBus : public sensio::bus::ISPIBus {
public:
    virtual ~MockSPIBus() = default;

    // Mocking: Status transfer(uint8_t csPin, std::span<const uint8_t> txData, std::span<uint8_t> rxData)
    MOCK_METHOD(sensio::Status, transfer, 
        (uint8_t csPin, std::span<const uint8_t> txData, std::span<uint8_t> rxData), (override));

    // Mocking: Status writeRegister(uint8_t csPin, uint8_t registerAddress, std::span<const uint8_t> data)
    MOCK_METHOD(sensio::Status, writeRegister, 
        (uint8_t csPin, uint8_t registerAddress, std::span<const uint8_t> data), (override));

    // Mocking: Status readRegister(uint8_t csPin, uint8_t registerAddress, std::span<uint8_t> buffer)
    MOCK_METHOD(sensio::Status, readRegister, 
        (uint8_t csPin, uint8_t registerAddress, std::span<uint8_t> buffer), (override));
};

} // namespace tests
} // namespace sensio