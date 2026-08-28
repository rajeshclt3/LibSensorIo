#pragma once

#include <gmock/gmock.h>
#include "bus/IUARTBus.hpp"

namespace sensio::tests::mocks {

class MockUartBus final : public sensio::bus::IUARTBus {
public:
    ~MockUartBus() override = default;

    // Mocking the std::span write method
    MOCK_METHOD(sensio::Status, write, (std::span<const uint8_t> data), (override));

    // Mocking the read method. The caller passes a span, and we update the bytesRead reference.
    MOCK_METHOD(sensio::Status, read, (std::span<uint8_t> buffer, size_t& bytesRead), (override));

    // Mocking the available bytes check
    MOCK_METHOD(size_t, available, (), (const, override));

    // Mocking the convenience string print method
    MOCK_METHOD(sensio::Status, print, (const char* str), (override));
};

} // namespace sensio::tests::mocks