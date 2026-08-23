# Architectural Deep Dive: BME280 Factory Calibration

This document outlines the theoretical and practical mechanics of extracting and applying factory calibration (trimming) parameters from the Bosch BME280 sensor over an I2C bus.

## 1. The Core Concept: Manufacturing Variance
In embedded hardware architecture, sensors cannot be treated as mathematically perfect out of the box. Due to microscopic manufacturing tolerances, if two identical chips are placed in the exact same environment, their analog-to-digital converters (ADCs) will yield slightly different raw integer values.

To solve this, the factory tests every individual sensor and burns a unique mathematical correction formula into its non-volatile memory. 

The raw data read from the BME280's measurement registers (Registers `0xF7` to `0xFD`) are arbitrary 20-bit and 16-bit integers. These are useless without the **calibration coefficients**—the unique variables required to scale those raw integers into standardized units (Celsius, hPa, %RH).

## 2. Coefficient Memory Layout
The BME280 requires a complex, asymmetrical mathematical polynomial to calculate environmental data accurately, resulting in 32 bytes of necessary calibration data.

*   **Temperature (6 Bytes):** Requires 3 coefficients (`dig_T1` to `dig_T3`). Temperature relies on a relatively linear curve correction.
*   **Pressure (18 Bytes):** Requires 9 coefficients (`dig_P1` to `dig_P9`). Pressure calculation is highly non-linear and physically affected by the temperature of the silicon.
*   **Humidity (8 Bytes):** Requires 6 coefficients (`dig_H1` to `dig_H6`). 

## 3. The 33-Byte I2C Read Quirk & The "Dead Byte"
While there are 32 bytes of actual calibration variables, the memory map forces us to read **33 bytes** across the I2C bus. 

The coefficients are stored in two disjointed blocks. To minimize I2C overhead, we perform two continuous burst reads rather than querying individual registers.

### Read Block 1 (26 Bytes) - Starting at Register `0x88`
This burst reads `0x88` through `0xA1`. It captures all Temperature and Pressure coefficients, plus exactly one Humidity coefficient (`dig_H1`). 

*   `0x88` to `0x9F`: Temperature and Pressure data.
*   **`0xA0`: The Dead Byte.** Bosch does not store any useful data here. We read it simply because it's faster to pull it during the burst than to stop and restart the transaction.
*   `0xA1`: The `dig_H1` coefficient.

### Read Block 2 (7 Bytes) - Starting at Register `0xE1`
This burst reads `0xE1` through `0xE7`. It captures the remaining Humidity coefficients (`dig_H2` through `dig_H6`).

**The Math:** 26 bytes (Block 1) + 7 bytes (Block 2) = **33 bytes read** - 1 dead byte = **32 bytes of usable data**.

## 4. The Packing Nightmare (Humidity Coefficients)
To save silicon space, Bosch aggressively packed the humidity coefficients. Some integers share physical registers, meaning the variables must be carefully reconstructed using bitwise operations.

For example, `dig_H4` and `dig_H5` are 12-bit signed integers that share register `0xE5` to store their lowest 4 bits (nibbles).

```cpp
// Conceptual C++17 Unpacking Example
// Assuming 'raw_bytes' is a std::span<uint8_t> covering 0xE1 to 0xE7

// dig_H4 [11:4] is in 0xE4 | [3:0] is in the lower nibble of 0xE5
int16_t dig_H4 = static_cast<int16_t>(
    (static_cast<int16_t>(raw_bytes[3]) << 4) | (raw_bytes[4] & 0x0F)
);

// dig_H5 [11:4] is in 0xE6 | [3:0] is in the upper nibble of 0xE5
int16_t dig_H5 = static_cast<int16_t>(
    (static_cast<int16_t>(raw_bytes[5]) << 4) | (raw_bytes[4] >> 4)
);
```

## 5. The Compensation Dependency Chain
Once the coefficients are loaded into memory, the mathematical compensation must be executed in a strict order:

1.  **Calculate Temperature First:** The temperature compensation equation generates a high-resolution global variable called `t_fine` (fine temperature).
2.  **Calculate Pressure & Humidity:** The physical silicon expands and contracts with heat. Therefore, you must inject the `t_fine` variable into the pressure and humidity formulas for them to calculate accurately.
