#pragma once
#include "bus/IUARTBus.hpp"
#include <driver/uart.h>

namespace sensio::platform::espidf {

class Esp32UartMaster final : public sensio::bus::IUARTBus {
public:
    // The explicit constructor that main.cpp is looking for
    explicit Esp32UartMaster(uart_port_t port, uint32_t baudRate, size_t rxBufferSize);
    ~Esp32UartMaster() override;

    // Delete copy constructors to prevent hardware resource contention
    Esp32UartMaster(const Esp32UartMaster&) = delete;
    Esp32UartMaster& operator=(const Esp32UartMaster&) = delete;

    // IUARTBus interface implementations
    Status write(std::span<const uint8_t> data) override;
    Status read(std::span<uint8_t> buffer, size_t& bytesRead) override;
    size_t available() const override;
    Status print(const char* str) override;

private:
    uart_port_t m_port;
};

} // namespace sensio::platform::espidf