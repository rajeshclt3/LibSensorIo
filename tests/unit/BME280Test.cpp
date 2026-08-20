#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <span>

#include "drivers/BME280.hpp"
#include "mocks/MockI2CBus.hpp"

using namespace testing;

namespace sensio {
namespace tests {

// Test Fixture: This sets up a fresh Mock and Sensor before every single test
class BME280Test : public ::testing::Test {
protected:
    MockI2CBus mockBus;
    // Inject the mock into the sensor driver
    sensio::drivers::BME280 sensor{mockBus, sensio::drivers::BME280::I2CAddress::PRIMARY};
};

// --- TEST 1: Happy Path (Initialization Succeeds) ---
TEST_F(BME280Test, InitSucceedsWithCorrectChipId) {
    // 1. Arrange: Tell the mock how to respond
    EXPECT_CALL(mockBus, readRegister(0x76, 0xD0, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            buffer[0] = 0x60; // 0x60 is the BME280 EXPECTED_CHIP_ID
            return sensio::Status::OK;
        }));

    // 2. Act: Call the function we are testing
    sensio::Status status = sensor.init();

    // 3. Assert: Verify the result
    ASSERT_EQ(status, sensio::Status::OK);
}

// --- TEST 2: Hardware Failure (Bus Disconnected) ---
TEST_F(BME280Test, InitFailsOnBusError) {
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
    // 1. Arrange: Expect writeRegister to be called for the reset register (0xE0)
    EXPECT_CALL(mockBus, writeRegister(0x76, 0xE0, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            // Verify the sensor is sending exactly the 0xB6 reset byte
            EXPECT_EQ(data.size(), 1);
            EXPECT_EQ(data[0], 0xB6);
            return sensio::Status::OK;
        }));

    // 2. Act & Assert
    ASSERT_EQ(sensor.reset(), sensio::Status::OK);
}

} // namespace tests
} // namespace sensio