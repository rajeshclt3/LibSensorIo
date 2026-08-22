#pragma once
#include <gmock/gmock.h>
#include "time/ITimeProvider.hpp"

namespace sensio ::tests {
class MockTimeProvider : public sensio::time::ITimeProvider {
public:
    virtual ~MockTimeProvider() = default;

    MOCK_METHOD(void, delayMs, (uint32_t ms), (override));
    MOCK_METHOD(uint32_t, getTicksMs, (), (override));
};

} // namespace sensio::tests