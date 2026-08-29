#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "drivers/SSD1306.hpp"
#include "bus/II2CBus.hpp" // Assuming this holds your sensio::bus::II2CBus interface
#include "common/Status.hpp"  // Assuming this holds your sensio::Status enum
#include "mocks/MockI2CBus.hpp" // Assuming you have a mock for the I2C bus interface
#include <span>
#include <array>

namespace sensio::tests {

// Test Fixture
class SSD1306Test : public ::testing::Test {
protected:
    MockI2CBus mock_bus;
    sensio::drivers::SSD1306 driver{mock_bus};
};

// Test 1 (Happy Path): Initialization sequence
// Test 1 (Happy Path): Initialization sequence
TEST_F(SSD1306Test, InitSendsCorrectConfigurationSequence) {
    EXPECT_CALL(mock_bus, write(sensio::drivers::SSD1306::I2C_ADDRESS, ::testing::_))
        .WillOnce([](uint8_t address, std::span<const uint8_t> data) {
            
            // Construct the expected 13-byte payload using the strongly-typed enum
            std::array<uint8_t, 13> expected = {
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::ControlCommand),       // 0x00
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::DisplayOff),           // 0xAE
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::SetMemoryAddressing),  // 0x20
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::HorizontalAddressing), // 0x00
                
                // --- Swapped Block Start ---
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::SetMultiplexRatio),    // 0xA8
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::MultiplexRatio32),     // 0x1F
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::SetComPinsConfig),     // 0xDA
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::ComPins32),            // 0x02
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::SetSegmentRemap),      // 0xA1
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::SetComScanDec),        // 0xC8
                // --- Swapped Block End ---
                
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::SetChargePump),        // 0x8D
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::ChargePumpEnable),     // 0x14
                static_cast<uint8_t>(sensio::drivers::SSD1306Command::DisplayOn)             // 0xAF
            };
            
            EXPECT_EQ(data.size(), expected.size());
            
            // GTest array comparison
            // Replace the std::equal check with this loop:
            for (size_t i = 0; i < expected.size(); ++i) {
                EXPECT_EQ(data[i], expected[i]) 
                    << "Mismatch at byte index " << i 
                    << " (Actual Hex: 0x" << std::hex << static_cast<int>(data[i]) 
                    << " vs Expected Hex: 0x" << static_cast<int>(expected[i]) << std::dec << ")";
            }
            
            return sensio::Status::OK;
        });

    EXPECT_EQ(driver.init(), sensio::Status::OK);
}

// Test 2 (Hardware Failure): Graceful handling of bus disconnect
TEST_F(SSD1306Test, InitFailsOnBusError) {
    EXPECT_CALL(mock_bus, write(::testing::_, ::testing::_))
        .WillOnce(::testing::Return(sensio::Status::BUS_ERROR));

    EXPECT_EQ(driver.init(), sensio::Status::BUS_ERROR);
}

// Test 3 (Data Transmission): Control byte prepended to the 512-byte payload
TEST_F(SSD1306Test, UpdatePrependsControlByteAndWritesBuffer) {
    EXPECT_CALL(mock_bus, write(sensio::drivers::SSD1306::I2C_ADDRESS, ::testing::_))
        .WillOnce([](uint8_t address, std::span<const uint8_t> data) {
            // Buffer must be exactly framebuffer (512) + control byte (1)
            EXPECT_EQ(data.size(), 513);
            
            // Validate the data control prefix byte is present
            EXPECT_EQ(data[0], 0x40);
            
            // Given the framebuffer is initially zeroed, verify the first payload byte
            EXPECT_EQ(data[1], 0x00);
            
            return sensio::Status::OK;
        });

    EXPECT_EQ(driver.update(), sensio::Status::OK);
}

// Test 4 (Hardware Failure): Ensure bus errors during data transmission are safely bubbled up
TEST_F(SSD1306Test, UpdateFailsOnBusError) {
    EXPECT_CALL(mock_bus, write(::testing::_, ::testing::_))
        .WillOnce(::testing::Return(sensio::Status::BUS_ERROR));

    // The driver should immediately return the hardware fault
    EXPECT_EQ(driver.update(), sensio::Status::BUS_ERROR);
}

// Test 5 (State Propagation/Edge Bytes): Verify framebuffer edits correctly map to the I2C payload
TEST_F(SSD1306Test, FramebufferMutationPropagatesToBus) {
    // 1. Get the framebuffer and mutate edge boundaries
    auto fb = driver.getFramebuffer();
    fb[0] = 0xAA;                                   // First byte of display RAM
    fb[sensio::drivers::SSD1306::FRAMEBUFFER_SIZE - 1] = 0x55; // Last byte of display RAM

    // 2. Setup expectation
    EXPECT_CALL(mock_bus, write(sensio::drivers::SSD1306::I2C_ADDRESS, ::testing::_))
        .WillOnce([](uint8_t address, std::span<const uint8_t> data) {
            // Verify total size
            EXPECT_EQ(data.size(), 513);
            
            // Verify control byte is untouched
            EXPECT_EQ(data[0], 0x40);
            
            // Verify the first modified byte is at offset 1
            EXPECT_EQ(data[1], 0xAA);
            
            // Verify the last modified byte is exactly at the end of the payload
            EXPECT_EQ(data[512], 0x55);
            
            // Spot check an unmodified middle byte to ensure no memory corruption
            EXPECT_EQ(data[256], 0x00);
            
            return sensio::Status::OK;
        });

    // 3. Trigger the update
    EXPECT_EQ(driver.update(), sensio::Status::OK);
}

} // namespace sensio::tests 