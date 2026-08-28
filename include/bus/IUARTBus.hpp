#pragma once
#include <cstdint>
#include <span>
#include "common/Status.hpp"

namespace sensio::bus {

class IUARTBus {
public:
    virtual ~IUARTBus() = default;

    // Core read/write operations using span to prevent buffer overflows
    virtual Status write(std::span<const uint8_t> data) = 0;
    virtual Status read(std::span<uint8_t> buffer, size_t& bytesRead) = 0;

    // Checks how many bytes are waiting in the hardware FIFO
    virtual size_t available() const = 0;

    // Convenience function for HIL testing (writing C-strings directly)
    virtual Status print(const char* str) = 0;
};

} // namespace sensio::bus