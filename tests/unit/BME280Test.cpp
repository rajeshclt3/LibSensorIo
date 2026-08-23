#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <span>

#include "drivers/BME280.hpp"
#include "mocks/MockI2CBus.hpp"
#include "mocks/MockTimeProvider.hpp"

using namespace testing;

namespace sensio::tests {

// Test Fixture: This sets up a fresh Mock and Sensor before every single test
class BME280TestBase {
protected:
    MockI2CBus mockBus;
    MockTimeProvider mockTimeProvider;
    // Inject the mock into the sensor driver
    sensio::drivers::BME280 sensor{mockBus, mockTimeProvider};

    void ExpectSuccessfulReset() {
        // 1. Expect the reset command write
        EXPECT_CALL(mockBus, writeRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::RESET), _))
            .WillOnce(Return(sensio::Status::OK));
        
        // 2. Ignore time-related calls so they don't clutter the test output
        EXPECT_CALL(mockTimeProvider, delayMs(_)).Times(AnyNumber());
        EXPECT_CALL(mockTimeProvider, getTicksMs()).WillRepeatedly(Return(0));

        // 3. Expect the NVM busy check and return 0x00 (Ready)
        EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::STATUS), _))
            .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
                buffer[0] = 0x00; 
                return sensio::Status::OK;
            }));
    }
};

class BME280Test : public BME280TestBase, public ::testing::Test {
};

// --- TEST 1: Happy Path (Initialization Succeeds) ---
TEST_F(BME280Test, InitSucceedsWithCorrectChipId) {

    ExpectSuccessfulReset();

    uint8_t dummyChipId[1] = { sensio::drivers::BME280::EXPECTED_CHIP_ID };
    uint8_t dummyCalib1[26] = {0}; // Blank dummy data is fine here, we just need it to return OK
    uint8_t dummyCalib2[7]  = {0};

    // 1. Expect CHIP_ID
    EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::CHIP_ID), _))
        .WillOnce(::testing::Invoke([&](uint8_t, uint8_t, std::span<uint8_t> data) {
            std::copy_n(dummyChipId, 1, data.data());
            return sensio::Status::OK;
        }));

    // 2. Expect Calibration Block 1 (Register 0x88)
    EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::CALIB_00_TO_25), _))
        .WillOnce(::testing::Invoke([&](uint8_t, uint8_t, std::span<uint8_t> data) {
            std::copy_n(dummyCalib1, 26, data.data());
            return sensio::Status::OK;
        }));

    // 3. Expect Calibration Block 2 (Register 0xE1)
    EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::CALIB_26_TO_41), _))
        .WillOnce(::testing::Invoke([&](uint8_t, uint8_t, std::span<uint8_t> data) {
            std::copy_n(dummyCalib2, 7, data.data());
            return sensio::Status::OK;
        }));

    ASSERT_EQ(sensor.init(), sensio::Status::OK);
}

// --- TEST 2: Hardware Failure (Bus Disconnected) ---
TEST_F(BME280Test, InitFailsOnBusError) {

    ExpectSuccessfulReset();

    // 1. Arrange: Simulate an I2C bus disconnect/timeout
    EXPECT_CALL(mockBus, readRegister(0x76, 0xD0, _))
        .WillOnce(Return(sensio::Status::BUS_ERROR));

    // 2. Act
    sensio::Status status = sensor.init();

    // 3. Assert: The driver should safely pass the error up
    ASSERT_EQ(status, sensio::Status::BUS_ERROR);
}

// --- TEST 3: Wrong Sensor Connected (Invalid ID) ---
TEST_F(BME280Test, InitFailsOnInvalidChipId) {

    ExpectSuccessfulReset();
    // 1. Arrange: Return success, but provide the wrong ID (e.g., 0x58 for BMP280)
    EXPECT_CALL(mockBus, readRegister(0x76, 0xD0, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            buffer[0] = 0x58; // Wrong ID
            return sensio::Status::OK;
        }));

    // 2. Act
    sensio::Status status = sensor.init();

    // 3. Assert: The driver must reject the sensor
    ASSERT_EQ(status, sensio::Status::INVALID_ID);
}

// --- TEST 4: Reset Command Sends Correct Bytes ---
TEST_F(BME280Test, ResetSendsCorrectPayload) {
    // 1. Verify the specific payload
    EXPECT_CALL(mockBus, writeRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::RESET), _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data.size(), 1);
            EXPECT_EQ(data[0], 0xB6);
            return sensio::Status::OK;
        }));

    // 2. Satisfy the timing and status checks triggered by reset()
    EXPECT_CALL(mockTimeProvider, delayMs(_)).Times(AnyNumber());
    EXPECT_CALL(mockTimeProvider, getTicksMs()).WillRepeatedly(Return(0));
    EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::STATUS), _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            buffer[0] = 0x00; 
            return sensio::Status::OK;
        }));

    // 3. Act & Assert
    ASSERT_EQ(sensor.reset(), sensio::Status::OK);
}
struct EnvironmentalDataSet {
    const char* testName;
    uint32_t rawTemp;
    uint32_t rawPress;
    uint32_t rawHum;
    float expectedTemp;  // °C
    float expectedPress; // hPa
    float expectedHum;   // %RH
};

// 2. The Parameterized Test Fixture
class BME280CompensationTest : public BME280TestBase, public ::testing::TestWithParam<EnvironmentalDataSet> {
protected:

    // Standardized datasheet calibration block for deterministic math testing
    uint8_t dummyCalib1[26] = {
        0x70, 0x6B, 0x43, 0x67, 0x18, 0xFC, // T1, T2, T3
        0x73, 0x8E, 0x42, 0xD6, 0xD0, 0x0B, // P1, P2, P3
        0x27, 0x22, 0x00, 0x00, 0xF9, 0xFF, // P4, P5, P6
        0x8C, 0x3C, 0xC8, 0xC6, 0x70, 0x17, // P7, P8, P9
        0x00, 0x4B                          // Dead byte, H1
    };
    uint8_t dummyCalib2[7] = { 0x43, 0x01, 0x00, 0x15, 0x08, 0x00, 0x1E };

    void SetUp() override {

        ExpectSuccessfulReset();

        // Pre-program the mock to always successfully initialize the sensor
        uint8_t dummyChipId[1] = { sensio::drivers::BME280::EXPECTED_CHIP_ID };
        
        // 1. CHIP ID
        EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::CHIP_ID), _))
            .WillOnce(::testing::Invoke([&](uint8_t, uint8_t, std::span<uint8_t> data) {
                std::copy_n(dummyChipId, 1, data.data());
                return sensio::Status::OK;
            }));
            
        // 2. CALIB BLOCK 1
        EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::CALIB_00_TO_25), _))
            .WillOnce(::testing::Invoke([&](uint8_t, uint8_t, std::span<uint8_t> data) {
                std::copy_n(dummyCalib1, 26, data.data());
                return sensio::Status::OK;
            }));
            
        // 3. CALIB BLOCK 2
        EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::CALIB_26_TO_41), _))
            .WillOnce(::testing::Invoke([&](uint8_t, uint8_t, std::span<uint8_t> data) {
                std::copy_n(dummyCalib2, 7, data.data());
                return sensio::Status::OK;
            }));

        ASSERT_EQ(sensor.init(), sensio::Status::OK);
    }
};

// 3. The Core Execution Logic (Runs once per dataset)
TEST_P(BME280CompensationTest, EvaluatesPolynomialMathAccurately) {
    EnvironmentalDataSet data = GetParam();

    // Pack the dummy raw inputs into the 8-byte I2C format
    uint8_t rawBuffer[8] = {
        static_cast<uint8_t>(data.rawPress >> 12), static_cast<uint8_t>(data.rawPress >> 4), static_cast<uint8_t>((data.rawPress & 0x0F) << 4),
        static_cast<uint8_t>(data.rawTemp >> 12),  static_cast<uint8_t>(data.rawTemp >> 4),  static_cast<uint8_t>((data.rawTemp & 0x0F) << 4),
        static_cast<uint8_t>(data.rawHum >> 8),    static_cast<uint8_t>(data.rawHum & 0xFF)
    };

    // Program the mock to deliver the specific edge-case data for this run
    // Program the mock to deliver the specific edge-case data for this run
    EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::PRESS_MSB), _))
        .WillOnce(::testing::Invoke([&](uint8_t, uint8_t, std::span<uint8_t> data) {
            // Safely copy our 8-byte rawBuffer into the span provided by the driver
            std::copy_n(rawBuffer, 8, data.data());
            return sensio::Status::OK;
        }));

    sensio::drivers::BME280::Measurements result;
    ASSERT_EQ(sensor.readMeasurements(result), sensio::Status::OK);

    // Assert that the C++ integer bit-shifting matches the expected physical boundaries
    EXPECT_NEAR(result.temperature, data.expectedTemp,  0.01f);
    EXPECT_NEAR(result.pressure,    data.expectedPress, 1.0f);
    EXPECT_NEAR(result.humidity,    data.expectedHum,   0.5f);
}

// 4. Boundary Value Injection (The Test Runner Matrix)
INSTANTIATE_TEST_SUITE_P(
    HardwareExtremes,
    BME280CompensationTest,
    ::testing::Values(
        // Name,            Raw Temp, Raw Press, Raw Hum, Expected T, Expected P, Expected H
        EnvironmentalDataSet{"DeepFreeze", 0x04B350, 0x053333, 0x0000, -41.80f, 871.19f,   0.0f}, // Hum clamped to 0
        EnvironmentalDataSet{"Freezing",   0x06C110, 0x066666, 0x3FFF,   0.81f, 805.03f,   0.0f},
        EnvironmentalDataSet{"Standard",   0x07EEF0, 0x080000, 0x7FFF,  25.09f, 657.77f,  53.79f},
        EnvironmentalDataSet{"Scorching",  0x0A9C30, 0x0A6666, 0xFFFF,  79.71f, 424.79f, 100.0f}  // Hum clamped to 100
    ),
    [](const ::testing::TestParamInfo<EnvironmentalDataSet>& info) {
        return info.param.testName;
    }
);

// --- TEST 5: Hardware Failure (NVM Copy Timeout) ---
TEST_F(BME280Test, ResetFailsOnNvmTimeout) {
    // 1. Arrange: Expect the reset command write
    EXPECT_CALL(mockBus, writeRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::RESET), _))
        .WillOnce(Return(sensio::Status::OK));
    
    // 2. Arrange: Simulate a ticking system clock
    uint32_t simulatedTime = 0;
    
    // Every time the driver asks for the time, give it our simulated time
    EXPECT_CALL(mockTimeProvider, getTicksMs())
        .WillRepeatedly(Invoke([&simulatedTime]() { return simulatedTime; }));
    
    // Every time the driver asks to delay, advance our simulated time
    EXPECT_CALL(mockTimeProvider, delayMs(_))
        .WillRepeatedly(Invoke([&simulatedTime](uint32_t ms) { simulatedTime += ms; }));

    // 3. Arrange: Force the STATUS register to ALWAYS return busy (Bit 0 = 1)
    EXPECT_CALL(mockBus, readRegister(_, static_cast<uint8_t>(sensio::drivers::BME280::Register::STATUS), _))
        .WillRepeatedly(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            buffer[0] = 0x01; // The im_update bit remains perpetually high
            return sensio::Status::OK;
        }));

    // 4. Act & Assert: The reset function must eventually abort and return TIMEOUT
    ASSERT_EQ(sensor.reset(), sensio::Status::TIMEOUT);
}

} // namespace sensio::tests