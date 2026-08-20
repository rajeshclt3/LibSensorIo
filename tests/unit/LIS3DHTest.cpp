#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <span>

#include "drivers/LIS3DH.hpp"
#include "mocks/MockSPIBus.hpp"

using namespace testing;

namespace sensio {
namespace tests {

class LIS3DHTest : public ::testing::Test {
protected:
    MockSPIBus mockBus;
    // We assign Chip Select (CS) pin 5 for this test
    const uint8_t csPin = 5; 
    sensio::drivers::LIS3DH sensor{mockBus, csPin};
};

// --- TEST 1: Happy Path (Initialization Succeeds) ---
TEST_F(LIS3DHTest, InitSucceedsWithCorrectDeviceId) {
    // 1. Arrange: Expect WHO_AM_I read (Reg 0x0F | SPI_READ_MASK 0x80 = 0x8F)
    EXPECT_CALL(mockBus, readRegister(csPin, 0x8F, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            buffer[0] = 0x33; // EXPECTED_DEVICE_ID
            return sensio::Status::OK;
        }));

    // 2. Arrange: Expect CTRL_REG1 write (Reg 0x20 | SPI_WRITE_MASK 0x00 = 0x20)
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x20, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data.size(), 1);
            EXPECT_EQ(data[0], 0x57); // The 100Hz turn-on command
            return sensio::Status::OK;
        }));

    // 3. Act & Assert
    ASSERT_EQ(sensor.init(), sensio::Status::OK);
}

// --- TEST 2: Wrong Sensor Connected ---
TEST_F(LIS3DHTest, InitFailsOnInvalidDeviceId) {
    // 1. Arrange: Return success, but with wrong ID
    EXPECT_CALL(mockBus, readRegister(csPin, 0x8F, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            buffer[0] = 0xFF; // Garbage ID
            return sensio::Status::OK;
        }));

    // 2. Act & Assert
    ASSERT_EQ(sensor.init(), sensio::Status::INVALID_ID);
}

// --- TEST 3: Math and Bit-Shifting Logic (Positive and Negative Forces) ---
TEST_F(LIS3DHTest, ReadAxesParsesLeftJustifiedDataCorrectly) {
    // 1. Arrange: Expect Burst Read on OUT_X_L 
    // Reg 0x28 | SPI_READ_MASK (0x80) | SPI_MULTI_MASK (0x40) = 0xE8
    EXPECT_CALL(mockBus, readRegister(csPin, 0xE8, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            // X-Axis: Let's simulate a raw value that, after >> 6, equals +1
            // 1 in 16-bit shifted left by 6 is 64 (0x0040)
            buffer[0] = 0x40; // X_L
            buffer[1] = 0x00; // X_H

            // Y-Axis: Let's simulate a raw value that, after >> 6, equals -1 (Two's Complement)
            // -1 is 0xFFFF. Shifted left by 6, it becomes 0xFFC0.
            buffer[2] = 0xC0; // Y_L
            buffer[3] = 0xFF; // Y_H

            // Z-Axis: Let's simulate 0
            buffer[4] = 0x00; // Z_L
            buffer[5] = 0x00; // Z_H

            return sensio::Status::OK;
        }));

    // 2. Act
    sensio::drivers::LIS3DH::AxesRaw data;
    sensio::Status status = sensor.readAxes(data);

    // 3. Assert
    ASSERT_EQ(status, sensio::Status::OK);
    EXPECT_EQ(data.x, 1);
    EXPECT_EQ(data.y, -1);
    EXPECT_EQ(data.z, 0);
}

} // namespace tests
} // namespace sensio