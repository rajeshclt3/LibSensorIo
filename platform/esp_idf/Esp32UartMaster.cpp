#include "Esp32UartMaster.hpp"
#include <cstring>

namespace sensio::platform::espidf {

Esp32UartMaster::Esp32UartMaster(uart_port_t port, uint32_t baudRate, size_t rxBufferSize)
    : m_port(port) {
    
    uart_config_t uart_config = {};
    uart_config.baud_rate = static_cast<int>(baudRate);
    uart_config.data_bits = UART_DATA_8_BITS;
    uart_config.parity    = UART_PARITY_DISABLE;
    uart_config.stop_bits = UART_STOP_BITS_1;
    uart_config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uart_config.source_clk = UART_SCLK_DEFAULT;

    // Configure parameters and install the driver completely within the class (RAII pattern)
    uart_param_config(m_port, &uart_config);
    uart_set_pin(m_port, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(m_port, static_cast<int>(rxBufferSize), 0, 0, nullptr, 0);
}

Esp32UartMaster::~Esp32UartMaster() {
    uart_driver_delete(m_port);
}

Status Esp32UartMaster::write(std::span<const uint8_t> data) {
    if (data.empty()) return Status::OK;

    int bytes_written = uart_write_bytes(m_port, data.data(), data.size());
    return (bytes_written >= 0) ? Status::OK : Status::BUS_ERROR;
}

Status Esp32UartMaster::read(std::span<uint8_t> buffer, size_t& bytesRead) {
    bytesRead = 0;
    if (buffer.empty()) return Status::OK;

    // Timeout is 0 for non-blocking behavior
    int read_len = uart_read_bytes(m_port, buffer.data(), buffer.size(), 0);
    
    if (read_len < 0) return Status::BUS_ERROR;
    
    bytesRead = static_cast<size_t>(read_len);
    return Status::OK;
}

size_t Esp32UartMaster::available() const {
    size_t length = 0;
    esp_err_t err = uart_get_buffered_data_len(m_port, &length);
    return (err == ESP_OK) ? length : 0;
}

Status Esp32UartMaster::print(const char* str) {
    if (!str) return Status::BUS_ERROR;
    
    size_t len = std::strlen(str);
    int bytes_written = uart_write_bytes(m_port, str, len);
    
    return (bytes_written == static_cast<int>(len)) ? Status::OK : Status::BUS_ERROR;
}

} // namespace sensio::platform::espidf