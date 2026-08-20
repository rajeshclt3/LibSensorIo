#include "drivers/LIS3DH.hpp"

namespace sensio {
namespace drivers {

sensio::Status LIS3DH::init() {
    uint8_t deviceId = 0;
    
    // 1. Verify communication and Chip ID
    sensio::Status status = readDeviceId(deviceId);
    if (status != sensio::Status::OK) {
        return status;
    }

    if (deviceId != EXPECTED_DEVICE_ID) {
        return sensio::Status::INVALID_ID;
    }

    // 2. Configure CTRL_REG1: Turn sensor ON (100Hz data rate) and enable X, Y, Z axes
    // Binary: 01010111 -> 0x57
    const uint8_t configData = 0x57; 
    std::span<const uint8_t> configSpan(&configData, 1);
    
    // Note: SPI requires the write mask (0x00), which doesn't change the register address,
    // but we use it here conceptually if the bus layer expects pre-masked addresses.
    // We assume the ISPIBus::writeRegister handles basic single-byte logic.
    return m_bus.writeRegister(m_csPin, static_cast<uint8_t>(Register::CTRL_REG1), configSpan);
}

sensio::Status LIS3DH::readDeviceId(uint8_t& deviceId) {
    std::span<uint8_t> bufferSpan(&deviceId, 1);

    // ST Sensors require the MSB to be 1 for a read operation
    uint8_t readReg = static_cast<uint8_t>(Register::WHO_AM_I) | SPI_READ_MASK;

    return m_bus.readRegister(m_csPin, readReg, bufferSpan);
}

sensio::Status LIS3DH::readAxes(AxesRaw& data) {
    // We need to read 6 bytes (L and H for X, Y, Z)
    uint8_t rawBuffer[6] = {0};
    std::span<uint8_t> bufferSpan(rawBuffer, 6);

    // To read multiple bytes in one burst, we must set BOTH the Read mask AND the Multi-byte mask
    uint8_t burstReg = static_cast<uint8_t>(Register::OUT_X_L) | SPI_READ_MASK | SPI_MULTI_MASK;

    sensio::Status status = m_bus.readRegister(m_csPin, burstReg, bufferSpan);
    if (status != sensio::Status::OK) {
        return status;
    }

    // Assemble the 16-bit values and perform the 6-bit right shift (for 10-bit normal mode)
    // rawBuffer[0] is X_L, rawBuffer[1] is X_H
    // 1. Safely assemble the unsigned bytes
    uint16_t raw_unsigned_x = (static_cast<uint16_t>(rawBuffer[1]) << 8) | static_cast<uint16_t>(rawBuffer[0]);
    // 2. Cast to signed, then perform the 6-bit shift
    data.x = static_cast<int16_t>(raw_unsigned_x) >> 6;

    uint16_t raw_unsigned_y = (static_cast<uint16_t>(rawBuffer[3]) << 8) | static_cast<uint16_t>(rawBuffer[2]);  
    // rawBuffer[2] is Y_L, rawBuffer[3] is Y_H
    data.y = static_cast<int16_t>(raw_unsigned_y) >> 6;
    
    uint16_t raw_unsigned_z = (static_cast<uint16_t>(rawBuffer[5]) << 8) | static_cast<uint16_t>(rawBuffer[4]);
    // rawBuffer[4] is Z_L, rawBuffer[5] is Z_H
    data.z = static_cast<int16_t>(raw_unsigned_z) >> 6;

    return sensio::Status::OK;
}

} // namespace drivers
} // namespace sensio