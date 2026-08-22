#pragma once
#include <cstdint>

namespace sensio::time {

class ITimeProvider {
public:
    virtual ~ITimeProvider() = default;
    virtual void delayMs(uint32_t ms) = 0;
    virtual uint32_t getTicksMs() = 0;
};

} // namespace sensio::time