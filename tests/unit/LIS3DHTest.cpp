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
TEST_F(LIS3DHTest, EnableFIFOSetsRegistersCorrectly) {
    uint8_t targetWatermark = 20;

    // 1. Arrange: Expect CTRL_REG5 write (FIFO_ENABLE)
    // Reg 0x24 | SPI_WRITE_MASK 0x00 = 0x24
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x24, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data.size(), 1);
            EXPECT_EQ(data[0], 0x40); // 0x40 = FIFO_ENABLE
            return sensio::Status::OK;
        }));

    // 2. Arrange: Expect FIFO_CTRL_REG write (STREAM_MODE | Watermark)
    // Reg 0x2E | SPI_WRITE_MASK 0x00 = 0x2E
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x2E, _))
        .WillOnce(Invoke([targetWatermark](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data.size(), 1);
            // 0x80 (Stream Mode) + 20
            EXPECT_EQ(data[0], static_cast<uint8_t>(sensio::drivers::LIS3DH::FifoMode::STREAM_MODE) | targetWatermark); 
            return sensio::Status::OK;
        }));

    // 3. Act & Assert
    ASSERT_EQ(sensor.enableFIFO(sensio::drivers::LIS3DH::FifoMode::STREAM_MODE, targetWatermark), sensio::Status::OK);
}

// --- TEST 5: FIFO Configuration Clamps Overflowing Watermarks ---
TEST_F(LIS3DHTest, EnableFIFOClampsWatermarkToMaximum) {
    uint8_t invalidWatermark = 100; // Well above the maximum 31 limit

    // Ignore the CTRL_REG5 write for this specific test
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x24, _)).WillOnce(Return(sensio::Status::OK));
    
    // Arrange: Verify the watermark is clamped to MAX_WATERMARK (31)
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x2E, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data[0], 0x9F); // 0x80 (Stream Mode) | 0x1F (Max Watermark 31)
            return sensio::Status::OK;
        }));

    // Act & Assert
    ASSERT_EQ(sensor.enableFIFO(sensio::drivers::LIS3DH::FifoMode::STREAM_MODE, invalidWatermark), sensio::Status::OK);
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
    sensio::Status status = sensor.readFifoBurst(dataSpan);

    // 3. Assert
    ASSERT_EQ(status, sensio::Status::OK);
    
    EXPECT_EQ(samples[0].x, 1);
    EXPECT_EQ(samples[0].y, -1);
    EXPECT_EQ(samples[0].z, 0);
    
    EXPECT_EQ(samples[1].x, 2);
    EXPECT_EQ(samples[1].y, 2);
    EXPECT_EQ(samples[1].z, 2);
}

// --- TEST 8: Interrupt Routing to INT1 ---
TEST_F(LIS3DHTest, ConfigureInterruptsRoutesWatermarkToINT1) {
    sensio::drivers::LIS3DH::InterruptConfig config;
    config.enableWatermark = true;
    config.routingPin = sensio::drivers::LIS3DH::InterruptPin::INT1;

    // Arrange: Expect CTRL_REG3 (0x22) to receive the WTM mask (0x04)
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x22, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data[0], 0x04); // WTM enabled on INT1
            return sensio::Status::OK;
        }));

    // Arrange: Expect CTRL_REG6 (0x25) to receive 0x00 (disabled)
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x25, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data[0], 0x00); 
            return sensio::Status::OK;
        }));

    // Act & Assert
    ASSERT_EQ(sensor.configureInterrupts(config), sensio::Status::OK);
}

// --- TEST 9: Interrupt Routing to INT2 with Multiple Flags ---
TEST_F(LIS3DHTest, ConfigureInterruptsRoutesOverrunAndDRDYToINT2) {
    sensio::drivers::LIS3DH::InterruptConfig config;
    config.enableOverrun = true;
    config.enableDataReady = true;
    config.routingPin = sensio::drivers::LIS3DH::InterruptPin::INT2;

    // Arrange: Expect CTRL_REG3 (0x22) to receive 0x00 (disabled)
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x22, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data[0], 0x00); 
            return sensio::Status::OK;
        }));

    // Arrange: Expect CTRL_REG6 (0x25) to receive OVRN (0x02) | I2_ZYXDA (0x10) = 0x12
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x25, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data[0], 0x12); 
            return sensio::Status::OK;
        }));

    // Act & Assert
    ASSERT_EQ(sensor.configureInterrupts(config), sensio::Status::OK);
}

// --- TEST 10: Disabling Interrupts Completely ---
TEST_F(LIS3DHTest, ConfigureInterruptsDisablesBothPinsWhenNoneSelected) {
    sensio::drivers::LIS3DH::InterruptConfig config;
    config.enableWatermark = true; // Should be ignored because routingPin is NONE
    config.routingPin = sensio::drivers::LIS3DH::InterruptPin::NONE;

    // Arrange: Expect both registers to be zeroed out
    EXPECT_CALL(mockBus, writeRegister(csPin, 0x22, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data[0], 0x00); 
            return sensio::Status::OK;
        }));

    EXPECT_CALL(mockBus, writeRegister(csPin, 0x25, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<const uint8_t> data) {
            EXPECT_EQ(data[0], 0x00); 
            return sensio::Status::OK;
        }));

    // Act & Assert
    ASSERT_EQ(sensor.configureInterrupts(config), sensio::Status::OK);
}

// --- TEST 11: SPI Bus Sabotage (Single Read Fails Fast) ---
TEST_F(LIS3DHTest, ReadAxesFailsFastOnBusCrash) {
    // 1. Arrange: Tell the mock bus to simulate a broken wire
    EXPECT_CALL(mockBus, readRegister(csPin, 0xE8, _))
        .WillOnce(Return(sensio::Status::BUS_ERROR));

    // 2. Act
    sensio::drivers::LIS3DH::AxesRaw data;
    sensio::Status status = sensor.readAxes(data);

    // 3. Assert: The driver must panic and propagate the error safely
    ASSERT_EQ(status, sensio::Status::BUS_ERROR);
}

// --- TEST 12: SPI Bus Sabotage (Burst Read Fails Fast) ---
TEST_F(LIS3DHTest, ReadFifoFailsFastOnBusCrash) {
    // 1. Arrange: Simulate failure during a high-speed burst read
    EXPECT_CALL(mockBus, readRegister(csPin, 0xE8, _))
        .WillOnce(Return(sensio::Status::BUS_ERROR));

    sensio::drivers::LIS3DH::AxesRaw buffer[10];
    std::span<sensio::drivers::LIS3DH::AxesRaw> span(buffer, 10);

    // 2. Act & Assert
    ASSERT_EQ(sensor.readFifoBurst(span), sensio::Status::BUS_ERROR);
}

// --- TEST 13: Physical Math Conversion (m/s^2) ---
TEST_F(LIS3DHTest, GetAccelerationCalculatesMetersPerSecondSquared) {
    // 1. Arrange: Feed the driver mathematically perfect raw values
    sensio::drivers::LIS3DH::AxesRaw rawData;
    rawData.x = 1;   // Minimum positive force
    rawData.y = -1;  // Minimum negative force
    rawData.z = 0;   // Zero force

    // 2. Act
    sensio::drivers::LIS3DH::Acceleration accel = sensor.getAcceleration(rawData);

    // 3. Assert: 
    // 1 LSB = 4mg = 0.004 Gs
    // 0.004 * 9.80665 = 0.0392266 m/s^2
    
    // We use EXPECT_NEAR because floating-point math has minor precision drift
    float expectedForce = 0.0392266f;
    EXPECT_NEAR(accel.x, expectedForce, 0.0001f);
    EXPECT_NEAR(accel.y, -expectedForce, 0.0001f); // Proves Two's Complement sign survives the math
    EXPECT_NEAR(accel.z, 0.0f, 0.0001f);
}

// --- TEST 14: Math Edge Case (Absolute Maximum Hardware Limits) ---
TEST_F(LIS3DHTest, GetAccelerationHandlesMaximum10BitLimits) {
    // 1. Arrange: 10-bit integer limits
    sensio::drivers::LIS3DH::AxesRaw rawData;
    rawData.x = 511;  // Max Positive (+511)
    rawData.y = -512; // Max Negative (-512)
    rawData.z = 0;

    // 2. Act
    sensio::drivers::LIS3DH::Acceleration accel = sensor.getAcceleration(rawData);

    // 3. Assert:
    // Max Positive: 511 * 0.004 * 9.80665 = 20.0447926
    // Max Negative: -512 * 0.004 * 9.80665 = -20.0840064
    EXPECT_NEAR(accel.x, 20.0448f, 0.0001f);
    EXPECT_NEAR(accel.y, -20.0840f, 0.0001f);
    EXPECT_NEAR(accel.z, 0.0f, 0.0001f);
}

// --- TEST 15: Driver Edge Case (Zero-Length Buffer) ---
TEST_F(LIS3DHTest, ReadFifoSafelyIgnoresZeroLengthBuffer) {
    // 1. Arrange: Empty span
    std::span<sensio::drivers::LIS3DH::AxesRaw> emptySpan;

    // 2. We EXPECT that the SPI bus is NEVER called (Times(0))
    EXPECT_CALL(mockBus, readRegister(_, _, _)).Times(0);

    // 3. Act & Assert: Driver should return OK but do nothing
    ASSERT_EQ(sensor.readFifoBurst(emptySpan), sensio::Status::OK);
}

// --- TEST 16: Driver Edge Case (Buffer Exceeds Hardware Limits) ---
TEST_F(LIS3DHTest, ReadFifoClampsOversizedBuffersToHardwareMaximum) {
    // 1. Arrange: User asks for 100 samples (impossible for this hardware)
    sensio::drivers::LIS3DH::AxesRaw hugeBuffer[100];
    std::span<sensio::drivers::LIS3DH::AxesRaw> span(hugeBuffer, 100);

    // 2. We EXPECT the driver to intercept this and only request 32 samples (192 bytes)
    EXPECT_CALL(mockBus, readRegister(csPin, 0xE8, _))
        .WillOnce(Invoke([](uint8_t, uint8_t, std::span<uint8_t> buffer) {
            // MAX_FIFO_SAMPLES (32) * BYTES_PER_SAMPLE (6) = 192 bytes
            EXPECT_EQ(buffer.size(), 192); 
            return sensio::Status::OK;
        }));

    // 3. Act & Assert
    ASSERT_EQ(sensor.readFifoBurst(span), sensio::Status::OK);
}

} // namespace tests