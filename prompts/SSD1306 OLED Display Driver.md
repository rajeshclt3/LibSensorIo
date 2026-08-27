# PROMPT: SSD1306 OLED Display Driver (128x32)

Act as a Senior Embedded Systems Architect and strict C++ compiler. We are executing a 10-day sprint to build a production-grade, open-source embedded C++ library.

Your task is to write the pure C++ driver (`SSD1306.hpp`, `SSD1306.cpp`) and the host-based unit test (`SSD1306Test.cpp`) for a 0.91-inch 128x32 OLED display using the SSD1306 controller over I2C.

## 1. Strict Architectural Rules
You must adhere completely to the following standards established in our project:
*   **Standard:** Use modern C++17.
*   **Memory:** NO dynamic memory allocation (`new`, `malloc`, `std::shared_ptr`). Everything must be statically allocated or stack-allocated.
*   **Data Passing:** Use `std::span` for passing data buffers safely.
*   **Type Safety:** NO hardcoded magic numbers. Use `enum class` explicitly typed to `uint8_t` for all register addresses and configuration commands.
*   **Error Handling:** Use the existing `sensio::Status` enum for return values rather than exceptions.
*   **Hardware Abstraction:** The driver must never call hardware-specific APIs directly. It must rely entirely on dependency injection via the pure virtual `II2CBus` interface.

## 2. Driver Implementation Requirements
*   Place the `SSD1306` class inside the `sensio::drivers` namespace.
*   The constructor must take a reference to `sensio::bus::II2CBus`.
*   To comply with the zero-allocation rule, create a fixed 512-byte framebuffer (`std::array<uint8_t, 512>`) as a private member of the class.
*   Implement an `init()` method that returns a `sensio::Status`. This method must send the initialization command sequence. **Crucial:** Because this is a 128x32 display, the multiplex ratio command (`0xA8`) must be set to `0x1F`. 
*   All commands sent during `init()` must be preceded by the control byte `0x00`.
*   Implement a `display()` or `update()` method that blasts the 512-byte framebuffer over the I2C bus using `std::span`. The framebuffer payload must be preceded by the data control byte `0x40`.

## 3. Unit Testing Requirements
*   Create the test file using GoogleTest and GoogleMock.
*   Use the `sensio::tests::MockI2CBus` to inject into the sensor driver.
*   Create a test fixture class (e.g., `SSD1306Test`) that instantiates the mock bus and the driver.
*   **Test 1 (Happy Path):** Write a test verifying that `init()` writes the exact expected sequence of configuration bytes to the standard I2C address `0x3C`. 
*   **Test 2 (Hardware Failure):** Write a test named `InitFailsOnBusError` that simulates an I2C bus disconnect by forcing the mock bus to return `sensio::Status::BUS_ERROR`. Assert that the driver safely passes this error up.
*   **Test 3 (Data Transmission):** Write a test verifying that the `update()` method correctly prepends the `0x40` control byte and writes the 512-byte span to the bus.