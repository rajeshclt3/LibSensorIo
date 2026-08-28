#pragma once

#include <stddef.h> // For size_t

// C++ name-mangling prevention (useful if we ever mix C and C++ files in ESP-IDF)
#ifdef __cplusplus
extern "C" {
#endif

// ---------------------------------------------------------
// HIL Serial Interface (Hardware Abstraction Layer)
// ---------------------------------------------------------

// Initializes the UART peripheral (baud rate, pins, buffers)
void hil_serial_init();

// Returns the number of bytes currently waiting in the RX buffer
size_t hil_serial_available();

// Reads a single character from the RX buffer (Non-blocking)
char hil_serial_read_char();

// Transmits a standard C-string back to the PC
void hil_serial_print(const char* str);

// Transmits a formatted string (like printf) back to the PC
void hil_serial_printf(const char* format, ...);

#ifdef __cplusplus
}
#endif