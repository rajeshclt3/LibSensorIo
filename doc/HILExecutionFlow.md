# Hardware-in-the-Loop (HIL) Execution Flow

This document outlines the complete round-trip execution of the HIL automated testing pipeline for `LibSensorIo`. The architecture spans from the host PC testing environment down to the bare-metal hardware registers, enforcing strict Object-Oriented C++ design and Dependency Injection.

## 1. The Host Execution (PC / CI Pipeline)
The execution begins in the Python virtual environment on the host machine.
*   **Framework:** `pytest` executes the test suite (e.g., `test_ssd1306_initialization`).
*   **Action:** Using the `pyserial` library, the script opens the USB serial connection.
*   **Protocol:** It transmits a raw, newline-terminated string: `CMD:SSD1306:INIT\n`.
*   **State:** Python blocks, waiting for a hardware response via `hil_board.readline()`.

## 2. The Physical Transport (UART over USB)
*   The byte string travels via USB to the development board's onboard USB-to-UART bridge (e.g., CP2102 or CH340).
*   The bridge converts USB packets into standard UART serial pulses (115200 baud).
*   These pulses enter the ESP32's hardware RX pin and are stored in the UART ring buffer.

## 3. The Platform Wrapper (ESP-IDF HAL)
*   **Class:** `sensio::platform::espidf::Esp32UartMaster`
*   **Interface:** `sensio::bus::IUARTBus`
*   **Action:** In `targets/esp32/main.cpp`, the infinite `while(true)` loop executes `hil_poll_serial(hil_uart)`. This passes the concrete UART object via Dependency Injection into the hardware-agnostic core logic.

## 4. The Polling Loop (Core Test Runner)
*   **File:** `core/test_runner.cpp`
*   **Action:** Inside `hil_poll_serial()`, the code queries `uart_bus.available()`.
*   **Processing:** It reads characters byte-by-byte into a static `rx_buffer`. Upon detecting a `\n` character, the loop completes the command string and passes the buffer to the routing layer.

## 5. The Core Router (Command Parser)
*   **File:** `core/command_parser.cpp`
*   **Action:** `process_incoming_command(rx_buffer, uart_bus)` takes control. 
*   **Logic:** It uses standard C pointer arithmetic (`std::strtok`) to parse the string with zero heap allocation. It validates the `CMD` prefix, identifies `SSD1306` as the target, extracts the `INIT` payload, and routes execution to the sensor-specific handler.

## 6. The Sensor Handler (Translation Layer)
*   **File:** `sensor_handlers/ssd1306_handler.cpp`
*   **Action:** `execute_ssd1306_action(payload, uart_bus)` bridges the string-based HIL protocol with the Object-Oriented C++ driver.
*   **Logic:** It evaluates `std::strcmp(action, "INIT")` and invokes the actual driver method: `display.init()`.

## 7. The C++ Driver & Physical I2C Bus
*   **Class:** `sensio::drivers::SSD1306` and `sensio::platform::espidf::Esp32I2cMaster`
*   **Action:** The driver prepares the initialization sequence array. Because it is completely decoupled from the hardware, it calls `i2c_bus_.write()`.
*   **Hardware:** This resolves to the concrete `Esp32I2cMaster` object. The ESP32 triggers its I2C silicon, blasting clock and data pulses out to the physical SSD1306 screen. 
*   **Verification:** The screen physically pulls the SDA line low to acknowledge (ACK) the bytes.

## 8. The Return Trip & Assertion
1.  The ESP32 I2C hardware detects the physical ACK and returns `ESP_OK`.
2.  `Esp32I2cMaster` translates this native code into the unified `sensio::Status::OK`.
3.  The driver passes `sensio::Status::OK` back up to the handler.
4.  The handler translates the success into text format: `uart_bus.print("OK\n")`.
5.  `Esp32UartMaster` pushes the string into the UART TX register.
6.  The bytes travel back up the USB cable to the host PC.
7.  Python's `readline()` receives `"OK\n"`.
8.  The `assert response == "OK"` statement evaluates to `True`, and `pytest` records a successful hardware validation pass.