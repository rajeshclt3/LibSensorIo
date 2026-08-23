#include "drivers/BME280.hpp"

namespace sensio {
namespace drivers {

sensio::Status BME280::init() {
    // 1. Force the hardware into a known default state immediately
    sensio::Status status = reset();
    if (status != sensio::Status::OK) {
        return status; // Escalate bus timeouts or NVM failures
    }

    uint8_t chipId = 0;
    status = readChipId(chipId);
    if (status != sensio::Status::OK) {
        return status;
    }

    if (chipId != EXPECTED_CHIP_ID) {
        return sensio::Status::INVALID_ID;
    }

    // 3. Load factory calibration
    status = loadCalibrationData();
    if (status != sensio::Status::OK) {
        return status;
    }

    // Chip is verified. Load the factory calibration coefficients immediately.
    return sensio::Status::OK;
}

sensio::Status BME280::reset() {
    const uint8_t resetCommand = static_cast<uint8_t>(Command::RESET);
    std::span<const uint8_t> dataSpan(&resetCommand, 1);

    sensio::Status status = m_bus.writeRegister(
        m_address, 
        static_cast<uint8_t>(Register::RESET), 
        dataSpan
    );
    if (status != sensio::Status::OK) {
        return status;
    }

    // 1. Mandatory hardware wake-up delay injected cleanly
    m_time.delayMs(RESET_WAKEUP_DELAY_MS);

    // 2. Bounded polling for NVM calibration copy completion
    const uint32_t timeoutMs = NVM_COPY_TIMEOUT_MS;
    const uint32_t startTicks = m_time.getTicksMs();

    while (isNvmBusy()) {
        if ((m_time.getTicksMs() - startTicks) > timeoutMs) {
            return sensio::Status::TIMEOUT;
        }
        m_time.delayMs(NVM_POLL_DELAY_MS);
    }

    return sensio::Status::OK;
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

bool BME280::isNvmBusy() {
    uint8_t statusReg = 0;
    std::span<uint8_t> bufferSpan(&statusReg, 1);

    // Read the STATUS register (0xF3)
    sensio::Status status = m_bus.readRegister(
        m_address, 
        static_cast<uint8_t>(Register::STATUS), 
        bufferSpan
    );

    // If the bus fails, we return true (busy). 
    // This safely forces the while-loop in reset() to eventually hit the timeout.
    if (status != sensio::Status::OK) {
        return true; 
    }

    // Return true if bit 0 (im_update) is 1
    return (statusReg & 0x01) != 0;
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

    data.temperature = compensateTemperature(rawTemp); // e.g., 24.5f °C
    data.pressure    = compensatePressure(rawPress);   // e.g., 1013.25f hPa
    data.humidity    = compensateHumidity(rawHum);     // e.g., 45.0f %

    return sensio::Status::OK;
}

sensio::Status BME280::loadCalibrationData() {
    // --- BLOCK 1: Registers 0x88 to 0xA1 (26 bytes) ---
    uint8_t block1[26] = {0};
    std::span<uint8_t> span1(block1, 26);
    
    sensio::Status status = m_bus.readRegister(
        m_address, 
        static_cast<uint8_t>(Register::CALIB_00_TO_25), 
        span1
    );
    if (status != sensio::Status::OK) return status;

    // Unpack Temperature Coefficients (Little Endian)
    m_calibData.dig_T1 = static_cast<uint16_t>((block1[1] << 8) | block1[0]);
    m_calibData.dig_T2 = static_cast<int16_t>((block1[3] << 8) | block1[2]);
    m_calibData.dig_T3 = static_cast<int16_t>((block1[5] << 8) | block1[4]);

    // Unpack Pressure Coefficients (Little Endian)
    m_calibData.dig_P1 = static_cast<uint16_t>((block1[7] << 8) | block1[6]);
    m_calibData.dig_P2 = static_cast<int16_t>((block1[9] << 8) | block1[8]);
    m_calibData.dig_P3 = static_cast<int16_t>((block1[11] << 8) | block1[10]);
    m_calibData.dig_P4 = static_cast<int16_t>((block1[13] << 8) | block1[12]);
    m_calibData.dig_P5 = static_cast<int16_t>((block1[15] << 8) | block1[14]);
    m_calibData.dig_P6 = static_cast<int16_t>((block1[17] << 8) | block1[16]);
    m_calibData.dig_P7 = static_cast<int16_t>((block1[19] << 8) | block1[18]);
    m_calibData.dig_P8 = static_cast<int16_t>((block1[21] << 8) | block1[20]);
    m_calibData.dig_P9 = static_cast<int16_t>((block1[23] << 8) | block1[22]);

    // Note: block1[24] is register 0xA0 (The Dead Byte - Ignored)
    m_calibData.dig_H1 = block1[25]; // Register 0xA1

    // --- BLOCK 2: Registers 0xE1 to 0xE7 (7 bytes) ---
    uint8_t block2[7] = {0};
    std::span<uint8_t> span2(block2, 7);
    
    status = m_bus.readRegister(
        m_address, 
        static_cast<uint8_t>(Register::CALIB_26_TO_41), 
        span2
    );
    if (status != sensio::Status::OK) return status;

    // Unpack remaining Humidity Coefficients
    m_calibData.dig_H2 = static_cast<int16_t>((block2[1] << 8) | block2[0]);
    m_calibData.dig_H3 = block2[2];
    
    // The aggressively packed 12-bit variables sharing block2[4] (Register 0xE5)
    m_calibData.dig_H4 = static_cast<int16_t>(
        (static_cast<int16_t>(block2[3]) << 4) | (block2[4] & 0x0F)
    );
    
    m_calibData.dig_H5 = static_cast<int16_t>(
        (static_cast<int16_t>(block2[5]) << 4) | (block2[4] >> 4)
    );
    
    m_calibData.dig_H6 = static_cast<int8_t>(block2[6]);

    return sensio::Status::OK;
}

float BME280::compensateTemperature(int32_t rawTemp) {
    // Bosch standard compensation algorithm
    int32_t var1 = ((((rawTemp >> 3) - (static_cast<int32_t>(m_calibData.dig_T1) << 1))) * 
                    (static_cast<int32_t>(m_calibData.dig_T2))) >> 11;
                    
    int32_t var2 = (((((rawTemp >> 4) - (static_cast<int32_t>(m_calibData.dig_T1))) * 
                      ((rawTemp >> 4) - (static_cast<int32_t>(m_calibData.dig_T1)))) >> 12) * 
                    (static_cast<int32_t>(m_calibData.dig_T3))) >> 14;
                    
    m_tFine = var1 + var2; // Update the global state needed for Pressure and Humidity
    
    float T = (m_tFine * 5 + 128) >> 8;
    return T / 100.0f; // Return Celsius
}

float BME280::compensatePressure(int32_t rawPress) {
    int64_t var1, var2, p;

    // Step 1: Utilize the global m_tFine generated by the temperature calculation
    var1 = (static_cast<int64_t>(m_tFine)) - 128000;
    var2 = var1 * var1 * static_cast<int64_t>(m_calibData.dig_P6);
    var2 = var2 + ((var1 * static_cast<int64_t>(m_calibData.dig_P5)) << 17);
    var2 = var2 + (static_cast<int64_t>(m_calibData.dig_P4) << 35);
    var1 = ((var1 * var1 * static_cast<int64_t>(m_calibData.dig_P3)) >> 8) + 
           ((var1 * static_cast<int64_t>(m_calibData.dig_P2)) << 12);
    var1 = (((static_cast<int64_t>(1) << 47) + var1)) * (static_cast<int64_t>(m_calibData.dig_P1)) >> 33;

    // Step 2: Prevent divide-by-zero exceptions (Hardware failure safeguard)
    if (var1 == 0) {
        return 0.0f; 
    }

    // Step 3: Compute the pressure using 64-bit integer arithmetic
    p = 1048576 - rawPress;
    p = (((p << 31) - var2) * 3125) / var1;
    var1 = ((static_cast<int64_t>(m_calibData.dig_P9)) * (p >> 13) * (p >> 13)) >> 25;
    var2 = ((static_cast<int64_t>(m_calibData.dig_P8)) * p) >> 19;

    p = ((p + var1 + var2) >> 8) + (static_cast<int64_t>(m_calibData.dig_P7) << 4);
    
    // Step 4: Convert final 256-scaled integer to a standard floating-point format (hPa)
    float pressurePa = static_cast<float>(p) / 256.0f;
    return pressurePa / 100.0f;
}

float BME280::compensateHumidity(int32_t rawHum) {
    int32_t v_x1_u32r;

    // Step 1: Utilize m_tFine
    v_x1_u32r = (m_tFine - (static_cast<int32_t>(76800)));

    // Step 2: Execute Bosch's 32-bit humidity polynomial
    v_x1_u32r = (((((rawHum << 14) - ((static_cast<int32_t>(m_calibData.dig_H4)) << 20) - 
                    ((static_cast<int32_t>(m_calibData.dig_H5)) * v_x1_u32r)) + 
                   (static_cast<int32_t>(16384))) >> 15) * 
                 (((((((v_x1_u32r * (static_cast<int32_t>(m_calibData.dig_H6))) >> 10) * 
                      (((v_x1_u32r * (static_cast<int32_t>(m_calibData.dig_H3))) >> 11) + 
                       (static_cast<int32_t>(32768)))) >> 10) + 
                    (static_cast<int32_t>(2097152))) * 
                   (static_cast<int32_t>(m_calibData.dig_H2)) + 8192) >> 14));
                   
    v_x1_u32r = (v_x1_u32r - (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) * 
                               (static_cast<int32_t>(m_calibData.dig_H1))) >> 4));
                               
    // Step 3: Clamp values to prevent boundary overflows (0% to 100% RH limits)
    v_x1_u32r = (v_x1_u32r < 0) ? 0 : v_x1_u32r;
    v_x1_u32r = (v_x1_u32r > 419430400) ? 419430400 : v_x1_u32r;

    // Step 4: Convert to percentage
    return static_cast<float>(v_x1_u32r >> 12) / 1024.0f;
}


} // namespace drivers
} // namespace sensio