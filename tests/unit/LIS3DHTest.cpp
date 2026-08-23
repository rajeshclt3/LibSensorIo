#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <span>

#include "drivers/LIS3DH.hpp"
#include "mocks/MockSPIBus.hpp"
#include "mocks/MockTimeProvider.hpp"

using namespace testing;

namespace sensio::tests {
class LIS3DHTest : public ::testing::Test {
protected:
    MockSPIBus mockBus;
    MockTimeProvider mockTimeProvider;

    // We assign Chip Select (CS) pin 5 for this test
    const uint8_t csPin = 5; 
    sensio::drivers::LIS3DH sensor{mockBus, mockTimeProvider, csPin};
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

    // 3. Arrange: Expect CTRL_REG4 write (Reg 0x23 | SPI_WRITE_MASK 0x00 = 0x23)
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x23, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data.size(), 1);
            EXPECT_EQ(data[0], 0x80); // BDU enabled, HR disabled
            return sensio::Status::OK;
        }));

    // 4. Arrange: Expect the 20ms hardware wake-up delay
    EXPECT_CALL(mockTimeProvider, delayMs(20)).Times(1);

    // 5. Act & Assert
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
    
    // We do not expect any writes or delays because it should fail fast
    EXPECT_CALL(mockBus, writeRegister(_, _, _)).Times(0);
    EXPECT_CALL(mockTimeProvider, delayMs(_)).Times(0);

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

// --- TEST 4: FIFO Configuration Sets Registers Correctly ---
TEST_F(LIS3DHTest, ConfigureFifoSetsRegistersAndEnablesInterrupt) {
    uint8_t targetWatermark = 20;

    // 1. Arrange: Expect CTRL_REG5 write (FIFO_ENABLE)
    // Reg 0x24 | SPI_WRITE_MASK 0x00 = 0x24
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x24, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data.size(), 1);
            EXPECT_EQ(data[0], 0x40); // CtrlReg5Config::FIFO_ENABLE
            return sensio::Status::OK;
        }));

    // 2. Arrange: Expect FIFO_CTRL_REG write (STREAM_MODE | Watermark)
    // Reg 0x2E | SPI_WRITE_MASK 0x00 = 0x2E
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x2E, _))
        .WillOnce(Invoke([targetWatermark](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data.size(), 1);
            EXPECT_EQ(data[0], 0x80 | targetWatermark); // 0x80 (Stream Mode) + 20
            return sensio::Status::OK;
        }));

    // 3. Arrange: Expect CTRL_REG3 write (INT1_WATERMARK_ENABLE)
    // Reg 0x22 | SPI_WRITE_MASK 0x00 = 0x22
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x22, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data.size(), 1);
            EXPECT_EQ(data[0], 0x04); // CtrlReg3Config::INT1_WATERMARK_ENABLE
            return sensio::Status::OK;
        }));

    // 4. Act & Assert
    ASSERT_EQ(sensor.configureFifo(targetWatermark), sensio::Status::OK);
}

// --- TEST 5: FIFO Configuration Clamps Overflowing Watermarks ---
TEST_F(LIS3DHTest, ConfigureFifoClampsWatermarkToMaximum) {
    uint8_t invalidWatermark = 100; // Well above the maximum 31 limit

    // Ignore the other registers for this specific test, we just want to verify 
    // the math going into FIFO_CTRL_REG.
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x24, _)).WillOnce(Return(sensio::Status::OK));
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x22, _)).WillOnce(Return(sensio::Status::OK));
    
    // Arrange: Verify the watermark is clamped to MAX_WATERMARK (31)
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x2E, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data[0], 0x9F); // 0x80 (Stream Mode) | 0x1F (Max Watermark 31)
            return sensio::Status::OK;
        }));

    // Act & Assert
    ASSERT_EQ(sensor.configureFifo(invalidWatermark), sensio::Status::OK);
}

// --- TEST 6: FIFO Configuration Aborts on Bus Error ---
TEST_F(LIS3DHTest, ConfigureFifoFailsFastOnBusError) {
    // Arrange: Simulate the bus failing on the very first write
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x24, _))
        .WillOnce(Return(sensio::Status::BUS_ERROR));

    // Ensure subsequent writes are never attempted
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x2E, _)).Times(0);
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x22, _)).Times(0);

    // Act & Assert
    ASSERT_EQ(sensor.configureFifo(20), sensio::Status::BUS_ERROR);
}

// --- TEST 7: ReadFifo Parses Multiple Frames and Respects Span Bounds ---
TEST_F(LIS3DHTest, ReadFifoParsesMultipleFramesCorrectly) {
    // 1. Arrange: We want to read 2 samples (12 bytes total)
    EXPECT_CALL(mockBus, readRegister(csPin, 0xE8, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            EXPECT_EQ(buffer.size(), 12); 

            // Sample 0: X = 1, Y = -1, Z = 0
            buffer[0] = 0x40; buffer[1] = 0x00; // X (+1: 0x0040)
            buffer[2] = 0xC0; buffer[3] = 0xFF; // Y (-1: 0xFFC0)
            buffer[4] = 0x00; buffer[5] = 0x00; // Z (0)

            // Sample 1: X = 2, Y = 2, Z = 2
            // 2 shifted left by 6 is 128 (0x0080 -> L: 0x80, H: 0x00)
            buffer[6]  = 0x80; buffer[7]  = 0x00; // X (+2)
            buffer[8]  = 0x80; buffer[9]  = 0x00; // Y (+2)
            buffer[10] = 0x80; buffer[11] = 0x00; // Z (+2)

            return sensio::Status::OK;
        }));

    sensio::drivers::LIS3DH::AxesRaw samples[2];
    std::span<sensio::drivers::LIS3DH::AxesRaw> dataSpan(samples, 2);

    // 2. Act
    sensio::Status status = sensor.readFifo(dataSpan);

    // 3. Assert
    ASSERT_EQ(status, sensio::Status::OK);
    
    EXPECT_EQ(samples[0].x, 1);
    EXPECT_EQ(samples[0].y, -1);
    EXPECT_EQ(samples[0].z, 0);
    
    EXPECT_EQ(samples[1].x, 2);
    EXPECT_EQ(samples[1].y, 2);
    EXPECT_EQ(samples[1].z, 2);
}

} // namespace tests