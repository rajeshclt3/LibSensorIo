#pragma once
#include <cstdint>

namespace sensio {

enum class Status : uint8_t {
    OK = 0,
    BUS_ERROR,
    INVALID_ID,
    TIMEOUT,
    NOT_SUPPORTED,
    DATA_READY,
    CONFIG_ERROR,
    BUFFER_OVERFLOW 
};

} // namespace sensio