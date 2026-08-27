#include "Esp32I2cMaster.hpp"
#include <algorithm>

namespace sensio::platform::espidf {

Esp32I2cMaster::Esp32I2cMaster(Port port, uint32_t timeoutMs) 
    : m_port(static_cast<i2c_port_t>(port)), 
      m_timeoutTicks(pdMS_TO_TICKS(timeoutMs)) {}

Status Esp32I2cMaster::write(uint8_t deviceAddress, std::span<const uint8_t> data) {
    if (data.empty()) return Status::OK;

    esp_err_t err = i2c_master_write_to_device(
        m_port, deviceAddress, data.data(), data.size(), m_timeoutTicks);

    if (err == ESP_ERR_TIMEOUT) return Status::TIMEOUT;
    return (err == ESP_OK) ? Status::OK : Status::BUS_ERROR;
}

Status Esp32I2cMaster::read(uint8_t deviceAddress, std::span<uint8_t> buffer) {
    if (buffer.empty()) return Status::OK;

    esp_err_t err = i2c_master_read_from_device(
        m_port, deviceAddress, buffer.data(), buffer.size(), m_timeoutTicks);

    if (err == ESP_ERR_TIMEOUT) return Status::TIMEOUT;
    return (err == ESP_OK) ? Status::OK : Status::BUS_ERROR;
}

Status Esp32I2cMaster::writeRegister(uint8_t deviceAddress, uint8_t registerAddress, std::span<const uint8_t> data) {
    if (data.size() + 1 > MAX_WRITE_BUFFER) {
        return Status::BUFFER_OVERFLOW;
    }

    // Stack-allocated buffer prepends the register address to the payload without malloc
    std::array<uint8_t, MAX_WRITE_BUFFER> txBuffer{};
    txBuffer[0] = registerAddress;
    std::copy(data.begin(), data.end(), txBuffer.begin() + 1);

    esp_err_t err = i2c_master_write_to_device(
        m_port, deviceAddress, txBuffer.data(), data.size() + 1, m_timeoutTicks);

    if (err == ESP_ERR_TIMEOUT) return Status::TIMEOUT;
    return (err == ESP_OK) ? Status::OK : Status::BUS_ERROR;
}

Status Esp32I2cMaster::readRegister(uint8_t deviceAddress, uint8_t registerAddress, std::span<uint8_t> buffer) {
    if (buffer.empty()) return Status::OK;

    esp_err_t err = i2c_master_write_read_device(
        m_port, deviceAddress, &registerAddress, 1, buffer.data(), buffer.size(), m_timeoutTicks);

    if (err == ESP_ERR_TIMEOUT) return Status::TIMEOUT;
    return (err == ESP_OK) ? Status::OK : Status::BUS_ERROR;
}

} // namespace sensio::platform::espidf