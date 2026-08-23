# BME280 Driver Development Guide

---

## 1. General Overview
* **Manufacturer:** Bosch Sensortec
* **Primary Function:** Combined digital humidity, barometric pressure, and temperature sensor
* **Operating Voltage Range:**
  * **VDD (Main Supply Voltage):** 1.71 V to 3.6 V
  * **VDDIO (Digital Interface Supply Voltage):** 1.2 V to 3.6 V

---

## 2. Communication Interfaces

### I2C Interface
* **Default I2C Address (7-bit):**
  * `0x76` (`0b1110110`): When pin `SDO` is tied to **GND**.
  * `0x77` (`0b1110111`): When pin `SDO` is tied to **VDDIO**.
  * *(Note: Pin `SDO` must never be left floating)*.
* **Maximum I2C Speed:** Standard (100 kHz), Fast (400 kHz), and High-Speed Mode (up to 3.4 MHz).
* **Clock Stretching:** The device does not perform clock stretching.

### SPI Interface
* **Supported SPI Modes:** Mode 0 (`CPOL = 0, CPHA = 0`) and Mode 3 (`CPOL = 1, CPHA = 1`).
* **Protocols Supported:** 4-wire SPI (standard) and 3-wire SPI (half-duplex via `spi3w_en`).
* **Maximum SPI Speed:** Up to 10 MHz.
* **Bit Order:** MSB first.
* **CRITICAL R/W Bit Mask:**
  * SPI utilizes only the lower 7 bits for the register address.
  * **Write:** Bit 7 (MSB) must be **`0`** -> `address & 0x7F`
  * **Read:** Bit 7 (MSB) must be **`1`** -> `address | 0x80`
* **CRITICAL Auto-Increment Mask:**
  * **No special bit mask is required.** Auto-increment occurs automatically across continuous burst reads and multiple register writes.

---

## 3. Critical Register Map

| Register Name | Address (Hex) | R/W | Reset Value | Description |
|---|---|---|---|---|
| `calib00...calib25` | `0x88` ... `0xA1` | R | Chip Unique | NVM trimming parameters for Temperature (`dig_T1..T3`), Pressure (`dig_P1..P9`), and Humidity (`dig_H1` at `0xA1`). |
| `id` | `0xD0` | R | `0x60` | Chip identification register (returns `0x60` for BME280). |
| `reset` | `0xE0` | W | `0x00` | Soft reset register. Writing `0xB6` triggers a full Power-On-Reset (POR). |
| `calib26...calib41` | `0xE1` ... `0xF0` | R | Chip Unique | NVM trimming parameters for Humidity (`dig_H2..H6` stored at `0xE1..0xE7`). |
| `ctrl_hum` | `0xF2` | R/W | `0x00` | Humidity oversampling settings (`osrs_h[2:0]`). |
| `status` | `0xF3` | R | `0x00` | Status bits: `measuring[3]` (conversion active), `im_update[0]` (NVM copy active). |
| `ctrl_meas` | `0xF4` | R/W | `0x00` | Controls `osrs_t[7:5]` (Temp), `osrs_p[4:2]` (Pressure), and `mode[1:0]` (Power mode). |
| `config` | `0xF5` | R/W | `0x00` | Inactive standby duration `t_sb[7:5]`, IIR filter constant `filter[4:2]`, and `spi3w_en[0]`. |
| `press_msb` | `0xF7` | R | `0x80` | Pressure data bits `[19:12]`. |
| `press_lsb` | `0xF8` | R | `0x00` | Pressure data bits `[11:4]`. |
| `press_xlsb` | `0xF9` | R | `0x00` | Pressure data bits `[3:0]` (stored in bits `[7:4]`). |
| `temp_msb` | `0xFA` | R | `0x80` | Temperature data bits `[19:12]`. |
| `temp_lsb` | `0xFB` | R | `0x00` | Temperature data bits `[11:4]`. |
| `temp_xlsb` | `0xFC` | R | `0x00` | Temperature data bits `[3:0]` (stored in bits `[7:4]`). |
| `hum_msb` | `0xFD` | R | `0x80` | Humidity data bits `[15:8]`. |
| `hum_lsb` | `0xFE` | R | `0x00` | Humidity data bits `[7:0]`. |

---

## 4. Initialization & Configuration

To initialize the sensor and begin continuous high-accuracy measurements, execute the following sequence:

1. **Power-On Stabilization:** Wait at least 2 ms after VDD > 1.58 V and VDDIO > 0.65 V.
2. **Verify Chip ID:** Read register `0xD0` and ensure the returned value is `0x60`.
3. **Soft Reset (Optional but Recommended):** Write `0xB6` to register `0xE0`. Wait 2 ms. Poll `status` (`0xF3`) bit 0 (`im_update`) until it clears to `0`.
4. **Read Trimming Parameters:** Read calibration blocks `0x88` to `0xA1` (26 bytes) and `0xE1` to `0xE7` (7 bytes) into memory.
5. **Configure Humidity Acquisition (`ctrl_hum` `0xF2`):**
   * Write `osrs_h[2:0]` (e.g., `0x01` for 1x oversampling).
   * *Note: Writes to `ctrl_hum` only take effect after a subsequent write to `ctrl_meas`.*
6. **Configure Filter & Standby (`config` `0xF5`):**
   * Set IIR filter coefficient and standby duration while the sensor is still in **Sleep Mode**.
   * Example: `filter = 4` (`0b010`), `t_sb = 0.5 ms` (`0b000`) -> Write `0x08` to `0xF5`.
7. **Configure Measurement & Set Mode (`ctrl_meas` `0xF4`):**
   * Set `osrs_t[2:0]`, `osrs_p[2:0]`, and `mode[1:0]`.
   * Modes: `00` = Sleep, `01` / `10` = Forced Mode (single-shot), `11` = Normal Mode (cyclic).
   * Example for Normal Mode with 1x oversampling: `(0x01 << 5) | (0x01 << 2) | (0x03)` -> Write `0x27` to `0xF4`.

---

## 5. Data Extraction & Math

### Raw ADC Data Structure
Output registers are laid out sequentially from `0xF7` to `0xFE` (8 bytes):
* **Pressure (`0xF7..0xF9`):** 20-bit unsigned, left-justified.
* **Temperature (`0xFA..0xFC`):** 20-bit unsigned, left-justified.
* **Humidity (`0xFD..0xFE`):** 16-bit unsigned, right-justified (standard big-endian).

```cpp
// Burst read 8 bytes starting from register 0xF7
uint8_t buffer[8]; 

uint32_t raw_press = (static_cast<uint32_t>(buffer[0]) << 12) |
                     (static_cast<uint32_t>(buffer[1]) << 4)  |
                     (static_cast<uint32_t>(buffer[2]) >> 4);

uint32_t raw_temp  = (static_cast<uint32_t>(buffer[3]) << 12) |
                     (static_cast<uint32_t>(buffer[4]) << 4)  |
                     (static_cast<uint32_t>(buffer[5]) >> 4);

uint32_t raw_hum   = (static_cast<uint32_t>(buffer[6]) << 8)  |
                      static_cast<uint32_t>(buffer[7]);
```

### Trimming Parameters Memory Unpacking

| Parameter | Register Addresses | Type |
|---|---|---|
| `dig_T1` | `0x88` (LSB) / `0x89` (MSB) | `uint16_t` |
| `dig_T2` | `0x8A` (LSB) / `0x8B` (MSB) | `int16_t` |
| `dig_T3` | `0x8C` (LSB) / `0x8D` (MSB) | `int16_t` |
| `dig_P1` | `0x8E` (LSB) / `0x8F` (MSB) | `uint16_t` |
| `dig_P2...P9` | `0x90...0x9F` (LSB/MSB pairs) | `int16_t` |
| `dig_H1` | `0xA1` | `uint8_t` |
| `dig_H2` | `0xE1` (LSB) / `0xE2` (MSB) | `int16_t` |
| `dig_H3` | `0xE3` | `uint8_t` |
| `dig_H4` | `0xE4` `[11:4]` / `0xE5[3:0]` `[3:0]` | `int16_t` (assembled as `(reg(0xE4) << 4) | (reg(0xE5) & 0x0F)`) |
| `dig_H5` | `0xE6` `[11:4]` / `0xE5[7:4]` `[3:0]` | `int16_t` (assembled as `(reg(0xE6) << 4) | (reg(0xE5) >> 4)`) |
| `dig_H6` | `0xE7` | `int8_t` |

### Bosch Integer Compensation Algorithms (C++ Implementation)

```cpp
// Global / instance variable needed across compensation calls
int32_t t_fine = 0;

// Returns temperature in DegC, resolution is 0.01 DegC (Output "5123" equals 51.23 C)
int32_t compensate_temperature(int32_t adc_T, const CalibrationData& calib) {
    int32_t var1 = ((((adc_T >> 3) - (static_cast<int32_t>(calib.dig_T1) << 1))) * 
                    (static_cast<int32_t>(calib.dig_T2))) >> 11;
                    
    int32_t var2 = (((((adc_T >> 4) - static_cast<int32_t>(calib.dig_T1)) * 
                      ((adc_T >> 4) - static_cast<int32_t>(calib.dig_T1))) >> 12) * 
                    (static_cast<int32_t>(calib.dig_T3))) >> 14;
                    
    t_fine = var1 + var2;
    return (t_fine * 5 + 128) >> 8;
}

// Returns pressure in Pa in Q24.8 format (Divide by 256 for Pa, or by 25600 for hPa)
// MUST run compensate_temperature() first to calculate t_fine!
uint32_t compensate_pressure(int32_t adc_P, const CalibrationData& calib) {
    int64_t var1 = static_cast<int64_t>(t_fine) - 128000;
    int64_t var2 = var1 * var1 * static_cast<int64_t>(calib.dig_P6);
    var2 = var2 + ((var1 * static_cast<int64_t>(calib.dig_P5)) << 17);
    var2 = var2 + (static_cast<int64_t>(calib.dig_P4) << 35);
    var1 = ((var1 * var1 * static_cast<int64_t>(calib.dig_P3)) >> 8) + 
           ((var1 * static_cast<int64_t>(calib.dig_P2)) << 12);
    var1 = (((static_cast<int64_t>(1) << 47) + var1) * static_cast<int64_t>(calib.dig_P1)) >> 33;

    if (var1 == 0) {
        return 0; // Avoid division by zero
    }

    int64_t p = 1048576 - adc_P;
    p = (((p << 31) - var2) * 3125) / var1;
    var1 = (static_cast<int64_t>(calib.dig_P9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (static_cast<int64_t>(calib.dig_P8) * p) >> 19;
    p = ((p + var1 + var2) >> 8) + (static_cast<int64_t>(calib.dig_P7) << 4);
    
    return static_cast<uint32_t>(p);
}

// Returns humidity in %RH in Q22.10 format (Divide by 1024 to obtain floating point %RH)
// MUST run compensate_temperature() first to calculate t_fine!
uint32_t compensate_humidity(int32_t adc_H, const CalibrationData& calib) {
    int32_t v_x1_u32r = t_fine - 76800;
    v_x1_u32r = (((((adc_H << 14) - (static_cast<int32_t>(calib.dig_H4) << 20) - 
                    (static_cast<int32_t>(calib.dig_H5) * v_x1_u32r)) + 16384) >> 15) * 
                 (((((((v_x1_u32r * static_cast<int32_t>(calib.dig_H6)) >> 10) * 
                      (((v_x1_u32r * static_cast<int32_t>(calib.dig_H3)) >> 11) + 32768)) >> 10) + 2097152) * 
                   static_cast<int32_t>(calib.dig_H2) + 8192) >> 14));
                   
    v_x1_u32r = v_x1_u32r - (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) * 
                              static_cast<int32_t>(calib.dig_H1)) >> 4);
    v_x1_u32r = (v_x1_u32r < 0) ? 0 : v_x1_u32r;
    v_x1_u32r = (v_x1_u32r > 419430400) ? 419430400 : v_x1_u32r;
    
    return static_cast<uint32_t>(v_x1_u32r >> 12);
}
```

---

## 6. Architect Notes & Hardware Quirks

1. **`ctrl_hum` Latch Quirk:** Writing to `ctrl_hum` (`0xF2`) does not take effect immediately. You must perform a subsequent write to `ctrl_meas` (`0xF4`) to latch the humidity configuration.
2. **`config` Write Restriction:** Writes to `config` (`0xF5`) while the sensor is actively running in **Normal Mode** may be ignored by the internal state machine. Always write `config` while in **Sleep Mode** prior to switching to Normal Mode.
3. **Hardware Shadowing via Burst Read:** Never read the output registers (`0xF7` to `0xFE`) individually. Performing an 8-byte burst read locks the internal shadow registers, ensuring that temperature, pressure, and humidity samples belong to the exact same conversion cycle and avoiding data corruption mid-read.
4. **I2C/SPI Protocol Locking:** Interface detection is automatic based on the CSB pin state at power-up. If CSB is pulled low even once, the chip locks permanently into SPI mode until power is completely cycled. For pure I2C designs, CSB must be tied directly to VDDIO.
5. **Light Sensitivity:** The sensor cavity features a vent hole exposing internal silicon. Strong direct light exposure induces photo-currents in the silicon, leading to measurement offsets. Shield the sensor enclosure from direct ambient light.