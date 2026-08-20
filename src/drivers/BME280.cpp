#include "drivers/BME280.hpp"

namespace sensio {
namespace drivers {

sensio::Status BME280::init() {
    uint8_t chipId = 0;
    
    // 1. Read the Chip ID to verify we are talking to a real BME280
    sensio::Status status = readChipId(chipId);
    if (status != sensio::Status::OK) {
        return status;
    }

    // 2. Validate the returned ID matches the Bosch datasheet
    if (chipId != EXPECTED_CHIP_ID) {
        return sensio::Status::INVALID_ID;
    }

    // (Future work: Here we would read the factory calibration data)

    return sensio::Status::OK;
}

sensio::Status BME280::reset() {
    // According to Bosch datasheet, writing 0xB6 to register 0xE0 triggers a soft reset
    const uint8_t resetCommand = 0xB6;
    
    // Create a safe span containing just our single command byte
    std::span<const uint8_t> dataSpan(&resetCommand, 1);

    // Ask the injected bus to write this data to the reset register
    return m_bus.writeRegister(
        m_address, 
        static_cast<uint8_t>(Register::RESET), 
        dataSpan
    );
}

sensio::Status BME280::readChipId(uint8_t& chipId) {
    // Create a safe span pointing to our output variable
    std::span<uint8_t> bufferSpan(&chipId, 1);

    // Ask the injected bus to read 1 byte from the CHIP_ID register
    return m_bus.readRegister(
        m_address, 
        static_cast<uint8_t>(Register::CHIP_ID), 
        bufferSpan
    );
}

sensio::Status BME280::readMeasurements(Measurements& data) {
    // We need exactly 8 bytes to hold Pressure (3), Temperature (3), and Humidity (2)
    uint8_t rawBuffer[8] = {0};
    std::span<uint8_t> bufferSpan(rawBuffer, 8);

    // Burst read starting from the first pressure register
    sensio::Status status = m_bus.readRegister(
        m_address, 
        static_cast<uint8_t>(Register::PRESS_MSB), 
        bufferSpan
    );

    if (status != sensio::Status::OK) {
        return status;
    }

    // --- RAW BYTE ASSEMBLY ---
    // The BME280 outputs 20-bit values for Temp/Pressure, and 16-bit for Humidity.
    
    // Assemble 20-bit Pressure (Registers 0xF7, 0xF8, 0xF9)
    // The safest, most explicit way to write this in C++
    uint32_t rawPress = (static_cast<uint32_t>(rawBuffer[0]) << 12) | 
                        (static_cast<uint32_t>(rawBuffer[1]) << 4)  | 
                        (static_cast<uint32_t>(rawBuffer[2]) >> 4);
    
    // Assemble 20-bit Temperature (Registers 0xFA, 0xFB, 0xFC)
    // The safest, most explicit way to write this in C++
    uint32_t rawTemp = (static_cast<uint32_t>(rawBuffer[3]) << 12) | 
                       (static_cast<uint32_t>(rawBuffer[4]) << 4)  | 
                       (static_cast<uint32_t>(rawBuffer[5]) >> 4);
    
    // Assemble 16-bit Humidity (Registers 0xFD, 0xFE)
    uint32_t rawHum = (static_cast<uint32_t>(rawBuffer[6]) << 8) | static_cast<uint32_t>(rawBuffer[7]);
    
    // --- COMPENSATION MATH (Conceptual) ---
    // NOTE: In the Bosch datasheet, these raw integers must be passed through
    // dozens of lines of bit-shifting algebra using 18 unique calibration words 
    // burned into the chip at the factory. 
    // 
    // For portfolio purposes, we encapsulate that ugly math in private helper 
    // functions like `compensateTemperature(rawTemp)`, which output the final floats.

    //data.temperature = compensateTemperature(rawTemp); // e.g., 24.5f °C
    //data.pressure    = compensatePressure(rawPress);   // e.g., 1013.25f hPa
    //data.humidity    = compensateHumidity(rawHum);     // e.g., 45.0f %

    return sensio::Status::OK;
}

} // namespace drivers
} // namespace sensio