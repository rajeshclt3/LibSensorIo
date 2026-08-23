Act as a Senior Embedded Systems Architect. I have attached the datasheet for a hardware sensor. 

Please thoroughly analyze this datasheet and generate a comprehensive, highly technical Markdown (.md) document designed specifically for an embedded C++ engineer who needs to write a driver for this device from scratch.

Format the Markdown file with the following strict structure:

# [Insert Sensor Name] Driver Development Guide

## 1. General Overview
* **Manufacturer:** 
* **Primary Function:** 
* **Operating Voltage Range:** 

## 2. Communication Interfaces
Extract the exact specifications for communicating with this chip.
* **I2C Interface:**
  * Default I2C Address (7-bit): [Specify both if there is an SDO/ADDR pin toggle]
  * Maximum I2C Speed: 
* **SPI Interface:**
  * Supported SPI Modes: (e.g., Mode 0, Mode 3)
  * Maximum SPI Speed:
  * MSB or LSB first?
  * **CRITICAL:** Are there specific Read/Write bit masks required in the address byte? (e.g., Does the MSB of the register address need to be 1 for a read operation?)
  * **CRITICAL:** Is there an auto-increment bit mask required for burst reading multiple bytes?

## 3. Critical Register Map
Provide a markdown table of the most important registers required to initialize the sensor and read its data. Exclude obscure calibration registers unless necessary.
| Register Name | Address (Hex) | R/W | Default/Reset Value | Description |
|---|---|---|---|---|
| (e.g., WHO_AM_I) | | | | |
| (e.g., CTRL_REG1) | | | | |
| (e.g., DATA_OUT_X) | | | | |

## 4. Initialization & Configuration
Provide the step-by-step sequence of register writes required to wake the sensor up from sleep mode, configure a standard data rate (e.g., 100Hz), and begin measuring.

## 5. Data Extraction & Math
Explain exactly how the raw data is formatted in the output registers.
* **Bit Resolution:** (e.g., 10-bit, 12-bit, 16-bit)
* **Justification:** Is the data Left-justified or Right-justified across the High/Low byte registers?
* **Sign Format:** Is the data in Two's Complement format?
* **Conversion Formula:** How do I convert the raw integer into physical units (e.g., mg/LSB for accelerometers, or Celsius for temperature)? Provide the exact math or bit-shifts needed.

## 6. Architect Notes / Quirks
List any strange behaviors, mandatory delays after boot, or unique hardware quirks mentioned in the datasheet that a software engineer might trip over.