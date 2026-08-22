#include <gtest/gtest.h>
#include <random>
#include "drivers/BME280.hpp"
#include "mocks/MockI2CBus.hpp"
#include "mocks/MockTimeProvider.hpp"

namespace sensio::tests{

// =========================================================================
// 1. THE BOSCH REFERENCE ENGINES (Pure C-Style)
// =========================================================================
static int32_t bosch_t_fine = 0;

float bosch_reference_compensate_T(int32_t adc_T, uint16_t dig_T1, int16_t dig_T2, int16_t dig_T3) {
    int32_t var1, var2;
    var1 = ((((adc_T >> 3) - ((int32_t)dig_T1 << 1))) * ((int32_t)dig_T2)) >> 11;
    var2 = (((((adc_T >> 4) - ((int32_t)dig_T1)) * ((adc_T >> 4) - ((int32_t)dig_T1))) >> 12) * ((int32_t)dig_T3)) >> 14;
    bosch_t_fine = var1 + var2;
    float T = (bosch_t_fine * 5 + 128) >> 8;
    return T / 100.0f;
}

float bosch_reference_compensate_P(int32_t adc_P, uint16_t dig_P1, int16_t dig_P2, int16_t dig_P3, 
                                   int16_t dig_P4, int16_t dig_P5, int16_t dig_P6, int16_t dig_P7, 
                                   int16_t dig_P8, int16_t dig_P9) {
    int64_t var1, var2, p;
    var1 = ((int64_t)bosch_t_fine) - 128000;
    var2 = var1 * var1 * (int64_t)dig_P6;
    var2 = var2 + ((var1 * (int64_t)dig_P5) << 17);
    var2 = var2 + (((int64_t)dig_P4) << 35);
    var1 = ((var1 * var1 * (int64_t)dig_P3) >> 8) + ((var1 * (int64_t)dig_P2) << 12);
    var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)dig_P1) >> 33;
    
    if (var1 == 0) { return 0.0f; } // avoid exception caused by division by zero
    
    p = 1048576 - adc_P;
    p = (((p << 31) - var2) * 3125) / var1;
    var1 = (((int64_t)dig_P9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (((int64_t)dig_P8) * p) >> 19;
    p = ((p + var1 + var2) >> 8) + (((int64_t)dig_P7) << 4);
    
    float pressurePa = (float)p / 256.0f;
    return pressurePa / 100.0f; // Return hPa
}

float bosch_reference_compensate_H(int32_t adc_H, uint8_t dig_H1, int16_t dig_H2, uint8_t dig_H3, 
                                   int16_t dig_H4, int16_t dig_H5, int8_t dig_H6) {
    int32_t v_x1_u32r;
    v_x1_u32r = (bosch_t_fine - ((int32_t)76800));
    v_x1_u32r = (((((adc_H << 14) - (((int32_t)dig_H4) << 20) - (((int32_t)dig_H5) * v_x1_u32r)) + 
                   ((int32_t)16384)) >> 15) * 
                 (((((((v_x1_u32r * ((int32_t)dig_H6)) >> 10) * 
                      (((v_x1_u32r * ((int32_t)dig_H3)) >> 11) + ((int32_t)32768))) >> 10) + 
                    ((int32_t)2097152)) * ((int32_t)dig_H2) + 8192) >> 14));
                    
    v_x1_u32r = (v_x1_u32r - (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) * ((int32_t)dig_H1)) >> 4));
    v_x1_u32r = (v_x1_u32r < 0) ? 0 : v_x1_u32r;
    v_x1_u32r = (v_x1_u32r > 419430400) ? 419430400 : v_x1_u32r;
    
    return (float)(v_x1_u32r >> 12) / 1024.0f;
}

// =========================================================================
// 2. THE FUZZ TEST FIXTURE
// =========================================================================
class BME280FuzzTest : public ::testing::Test {
protected:
    class BME280Exposed : public sensio::drivers::BME280 {
    public:
        explicit BME280Exposed(sensio::bus::II2CBus& bus, sensio::time::ITimeProvider& timeProvider) : BME280(bus, timeProvider) {}
        using BME280::compensateTemperature;
        using BME280::compensatePressure;
        using BME280::compensateHumidity;
        using BME280::m_calibData;
        
        // Expose m_tFine so we can inject random internal temperature states
        void setTFine(int32_t tFine) { m_tFine = tFine; }
    };

    sensio::tests::MockI2CBus mockBus;
    sensio::tests::MockTimeProvider mockTimeProvider;
    
    // Shared random distributions
    std::mt19937 rng{42}; 
    std::uniform_int_distribution<int32_t> adcDist{0, 1048575};        // 20-bit raw ADC
    std::uniform_int_distribution<uint16_t> u16Dist{0, 65535};         // Unsigned 16-bit
    std::uniform_int_distribution<int16_t>  i16Dist{-32768, 32767};    // Signed 16-bit
    std::uniform_int_distribution<uint16_t> u8Dist{0, 255};            // Unsigned 8-bit
    std::uniform_int_distribution<int16_t>  i8Dist{-128, 127};         // Signed 8-bit
    
    // Simulates m_tFine from deep freeze to scorching hot
    std::uniform_int_distribution<int32_t> tFineDist{-100000, 300000}; 

    const int ITERATIONS = 10000;
};

// =========================================================================
// 3. THE FUZZ EXECUTION LOOPS
// =========================================================================
TEST_F(BME280FuzzTest, TemperatureTranslationIsMathematicallyIdentical) {
    BME280Exposed sensor(mockBus, mockTimeProvider);

    for (int i = 0; i < ITERATIONS; ++i) {
        int32_t randomAdc = adcDist(rng);
        sensor.m_calibData.dig_T1 = u16Dist(rng);
        sensor.m_calibData.dig_T2 = i16Dist(rng);
        sensor.m_calibData.dig_T3 = i16Dist(rng);

        float expectedBoschOutput = bosch_reference_compensate_T(
            randomAdc, sensor.m_calibData.dig_T1, sensor.m_calibData.dig_T2, sensor.m_calibData.dig_T3
        );
        float actualCppOutput = sensor.compensateTemperature(randomAdc);

        EXPECT_FLOAT_EQ(actualCppOutput, expectedBoschOutput) 
            << "Temp Fuzz failure at iteration " << i;
    }
}

TEST_F(BME280FuzzTest, PressureTranslationIsMathematicallyIdentical) {
    BME280Exposed sensor(mockBus, mockTimeProvider);

    for (int i = 0; i < ITERATIONS; ++i) {
        int32_t randomAdc = adcDist(rng);
        int32_t randomTFine = tFineDist(rng);
        
        // Inject the simulated temperature state into both engines
        bosch_t_fine = randomTFine;
        sensor.setTFine(randomTFine);

        sensor.m_calibData.dig_P1 = u16Dist(rng);
        sensor.m_calibData.dig_P2 = i16Dist(rng);
        sensor.m_calibData.dig_P3 = i16Dist(rng);
        sensor.m_calibData.dig_P4 = i16Dist(rng);
        sensor.m_calibData.dig_P5 = i16Dist(rng);
        sensor.m_calibData.dig_P6 = i16Dist(rng);
        sensor.m_calibData.dig_P7 = i16Dist(rng);
        sensor.m_calibData.dig_P8 = i16Dist(rng);
        sensor.m_calibData.dig_P9 = i16Dist(rng);

        float expectedBoschOutput = bosch_reference_compensate_P(
            randomAdc, sensor.m_calibData.dig_P1, sensor.m_calibData.dig_P2, 
            sensor.m_calibData.dig_P3, sensor.m_calibData.dig_P4, sensor.m_calibData.dig_P5, 
            sensor.m_calibData.dig_P6, sensor.m_calibData.dig_P7, sensor.m_calibData.dig_P8, 
            sensor.m_calibData.dig_P9
        );
        float actualCppOutput = sensor.compensatePressure(randomAdc);

        EXPECT_FLOAT_EQ(actualCppOutput, expectedBoschOutput) 
            << "Pressure Fuzz failure at iteration " << i;
    }
}

TEST_F(BME280FuzzTest, HumidityTranslationIsMathematicallyIdentical) {
    BME280Exposed sensor(mockBus, mockTimeProvider);

    for (int i = 0; i < ITERATIONS; ++i) {
        // Humidity ADC is 16-bit
        int32_t randomAdc = adcDist(rng) & 0xFFFF; 
        int32_t randomTFine = tFineDist(rng);
        
        bosch_t_fine = randomTFine;
        sensor.setTFine(randomTFine);

        sensor.m_calibData.dig_H1 = static_cast<uint8_t>(u8Dist(rng));
        sensor.m_calibData.dig_H2 = i16Dist(rng);
        sensor.m_calibData.dig_H3 = static_cast<uint8_t>(u8Dist(rng));
        sensor.m_calibData.dig_H4 = i16Dist(rng);
        sensor.m_calibData.dig_H5 = i16Dist(rng);
        sensor.m_calibData.dig_H6 = static_cast<int8_t>(i8Dist(rng));

        float expectedBoschOutput = bosch_reference_compensate_H(
            randomAdc, sensor.m_calibData.dig_H1, sensor.m_calibData.dig_H2, 
            sensor.m_calibData.dig_H3, sensor.m_calibData.dig_H4, 
            sensor.m_calibData.dig_H5, sensor.m_calibData.dig_H6
        );
        float actualCppOutput = sensor.compensateHumidity(randomAdc);

        EXPECT_FLOAT_EQ(actualCppOutput, expectedBoschOutput) 
            << "Humidity Fuzz failure at iteration " << i;
    }
}

} // namespace tests::sensio