#include "drivers/LIS3DH.hpp"

namespace sensio::drivers {

sensio::Status LIS3DH::init() {
    uint8_t deviceId = 0;
    
    sensio::Status status = readDeviceId(deviceId);
    if (status != sensio::Status::OK) {
        return status;
    }

    if (deviceId != EXPECTED_DEVICE_ID) {
        return sensio::Status::INVALID_ID;
    }

    // Configure CTRL_REG1: Turn sensor ON (100Hz) and enable X, Y, Z
    const uint8_t ctrlReg1 = static_cast<uint8_t>(CtrlReg1Config::ODR_100HZ_XYZ_EN); 
    std::span<const uint8_t> span1(&ctrlReg1, 1);
    status = writeRegister(Register::CTRL_REG1, span1);
    if (status != sensio::Status::OK) return status;       

    // 2. CTRL_REG4: Enable Block Data Update (BDU) to prevent tearing
    // 0x80 ensures BDU = 1 and HR = 0 (Explicit 10-bit normal mode)
    const uint8_t ctrlReg4 = static_cast<uint8_t>(CtrlReg4Config::BDU_ENABLE_HR_DISABLE); 
    std::span<const uint8_t> span4(&ctrlReg4, 1);
    status = writeRegister(Register::CTRL_REG4, span4);
    if (status != sensio::Status::OK) return status;

    // 3. Hardware Wake-Up Delay (Requires injecting ITimeProvider into LIS3DH)
    m_time.delayMs(20); // Allow sensor internal mechanical filters to settle

    return sensio::Status::OK;
}

sensio::Status LIS3DH::readDeviceId(uint8_t& deviceId) {
    std::span<uint8_t> bufferSpan(&deviceId, 1);
    return readRegisters(Register::WHO_AM_I, bufferSpan);
}

sensio::Status LIS3DH::readAxes(AxesRaw& data) {
    uint8_t rawBuffer[6] = {0};
    std::span<uint8_t> bufferSpan(rawBuffer, 6);

    sensio::Status status = readRegisters(Register::OUT_X_L, bufferSpan);
    if (status != sensio::Status::OK) {
        return status;
    }

    // Assemble unsigned 16-bit values, cast to signed, then perform 6-bit shift (10-bit normal mode)
    uint16_t raw_unsigned_x = (static_cast<uint16_t>(rawBuffer[1]) << 8) | static_cast<uint16_t>(rawBuffer[0]);
    data.x = static_cast<int16_t>(raw_unsigned_x) >> 6;

    uint16_t raw_unsigned_y = (static_cast<uint16_t>(rawBuffer[3]) << 8) | static_cast<uint16_t>(rawBuffer[2]);  
    data.y = static_cast<int16_t>(raw_unsigned_y) >> 6;
    
    uint16_t raw_unsigned_z = (static_cast<uint16_t>(rawBuffer[5]) << 8) | static_cast<uint16_t>(rawBuffer[4]);
    data.z = static_cast<int16_t>(raw_unsigned_z) >> 6;

    return sensio::Status::OK;
}

sensio::Status LIS3DH::readRegisters(Register reg, std::span<uint8_t> data) {
    // Automatically apply the read mask
    uint8_t spiReg = static_cast<uint8_t>(reg) | SPI_READ_MASK;
    
    // Automatically apply the auto-increment multi-mask if buffer > 1 byte
    if (data.size() > 1) {
        spiReg |= SPI_MULTI_MASK;
    }

    return m_bus.readRegister(m_csPin, spiReg, data);
}

sensio::Status LIS3DH::writeRegister(Register reg, std::span<const uint8_t> data) {
    uint8_t spiReg = static_cast<uint8_t>(reg) | SPI_WRITE_MASK; 
    return m_bus.writeRegister(m_csPin, spiReg, data);
}

sensio::Status LIS3DH::configureFifo(uint8_t watermarkLevel) {
    // 1. Safety check: FIFO can only hold 32 samples (0-31)
    if (watermarkLevel > MAX_WATERMARK) {
        watermarkLevel = MAX_WATERMARK; 
    }

    // 2. Enable the FIFO memory block (CTRL_REG5)
    const uint8_t ctrlReg5 = static_cast<uint8_t>(CtrlReg5Config::FIFO_ENABLE);
    std::span<const uint8_t> span5(&ctrlReg5, 1);
    sensio::Status status = writeRegister(Register::CTRL_REG5, span5);
    if (status != sensio::Status::OK) {
        return status;
    }

    // 3. Set Stream Mode and inject the watermark level (FIFO_CTRL_REG)
    const uint8_t fifoCtrl = static_cast<uint8_t>(FifoMode::STREAM_MODE) | 
                             (watermarkLevel & WATERMARK_MASK);
    std::span<const uint8_t> spanFifo(&fifoCtrl, 1);
    status = writeRegister(Register::FIFO_CTRL_REG, spanFifo);
    if (status != sensio::Status::OK) {
        return status;
    }

    // 4. Route the watermark trigger to the physical INT1 pin (CTRL_REG3)
    const uint8_t ctrlReg3 = static_cast<uint8_t>(CtrlReg3Config::INT1_WATERMARK_ENABLE);
    std::span<const uint8_t> span3(&ctrlReg3, 1);
    
    return writeRegister(Register::CTRL_REG3, span3);
}

sensio::Status LIS3DH::readFifoBurst(std::span<AxesRaw> dataBuffer) {
    size_t samplesToRead = dataBuffer.size();
    
    // 1. Fast exit if requested size is 0
    if (samplesToRead == 0) {
        return sensio::Status::OK; 
    }

    // 2. Clamp requested size to hardware reality
    if (samplesToRead > MAX_FIFO_SAMPLES) {
        samplesToRead = MAX_FIFO_SAMPLES;
    }

    // 3. Allocate fixed maximum buffer on the stack. 
    // Uninitialized to save CPU cycles, as SPI DMA will directly overwrite the target span.
    uint8_t rawBuffer[MAX_FIFO_BYTES]; 
    
    // 4. Create a precise sub-span
    size_t bytesToRead = samplesToRead * BYTES_PER_SAMPLE;
    std::span<uint8_t> readSpan(rawBuffer, bytesToRead);

    // 5. Execute burst read
    sensio::Status status = readRegisters(Register::OUT_X_L, readSpan);
    if (status != sensio::Status::OK) {
        return status;
    }

    // 6. Safely parse via constant offsets
    for (size_t i = 0; i < samplesToRead; ++i) {
        size_t offset = i * BYTES_PER_SAMPLE;

        // X-Axis
        uint16_t raw_x = (static_cast<uint16_t>(readSpan[offset + 1]) << 8) | readSpan[offset];
        dataBuffer[i].x = static_cast<int16_t>(raw_x) >> 6;

        // Y-Axis
        uint16_t raw_y = (static_cast<uint16_t>(readSpan[offset + 3]) << 8) | readSpan[offset + 2];
        dataBuffer[i].y = static_cast<int16_t>(raw_y) >> 6;

        // Z-Axis
        uint16_t raw_z = (static_cast<uint16_t>(readSpan[offset + 5]) << 8) | readSpan[offset + 4];
        dataBuffer[i].z = static_cast<int16_t>(raw_z) >> 6;
    }

    return sensio::Status::OK;
}

sensio::Status LIS3DH::enableFIFO(FifoMode mode, uint8_t watermarkLevel) {
    if (watermarkLevel > MAX_WATERMARK) {
        watermarkLevel = MAX_WATERMARK; 
    }

    // Enable the FIFO memory block (CTRL_REG5)
    const uint8_t ctrlReg5 = static_cast<uint8_t>(CtrlReg5Config::FIFO_ENABLE);
    std::span<const uint8_t> span5(&ctrlReg5, 1);
    sensio::Status status = writeRegister(Register::CTRL_REG5, span5);
    if (status != sensio::Status::OK) return status;

    // Set Mode and inject the watermark level (FIFO_CTRL_REG)
    const uint8_t fifoCtrl = static_cast<uint8_t>(mode) | (watermarkLevel & WATERMARK_MASK);
    std::span<const uint8_t> spanFifo(&fifoCtrl, 1);
    
    return writeRegister(Register::FIFO_CTRL_REG, spanFifo);
}

sensio::Status LIS3DH::configureInterrupts(const InterruptConfig& config) {
    // CTRL_REG3 handles INT1 routing
    uint8_t ctrlReg3 = 0x00; 
    // CTRL_REG6 handles INT2 routing (assuming added to Register enum)
    uint8_t ctrlReg6 = 0x00; 

    uint8_t interruptMask = 0;
    if (config.enableWatermark) interruptMask |= 0x04; // WTM bit
    if (config.enableOverrun)   interruptMask |= 0x02; // OVRN bit
    if (config.enableDataReady) interruptMask |= 0x10; // I1_ZYXDA bit

    if (config.routingPin == InterruptPin::INT1) {
        ctrlReg3 = interruptMask;
    } else if (config.routingPin == InterruptPin::INT2) {
        ctrlReg6 = interruptMask;
    } else {
        // If NONE, we write 0x00 to both to disable
    }

    std::span<const uint8_t> span3(&ctrlReg3, 1);
    sensio::Status status = writeRegister(Register::CTRL_REG3, span3);
    if (status != sensio::Status::OK) return status;

    // Assuming Register::CTRL_REG6 is added to the enum (0x25)
    std::span<const uint8_t> span6(&ctrlReg6, 1);
    return writeRegister(static_cast<Register>(0x25), span6); 
}

sensio::drivers::LIS3DH::Acceleration sensio::drivers::LIS3DH::getAcceleration(const AxesRaw& rawData) const {
    // Lambda to cleanly convert a single raw axis
    auto convert = [](int16_t raw) -> float {
        // Step 1: Convert raw LSB to Earth Gs (milli-Gs / 1000)
        float gForce = (static_cast<float>(raw) * SENSITIVITY_2G_NORMAL_MG) / 1000.0f;
        // Step 2: Convert Earth Gs to m/s^2
        return gForce * GRAVITY_EARTH;
    };

    return {
        convert(rawData.x),
        convert(rawData.y),
        convert(rawData.z)
    };
}

} // namespace sensio::drivers