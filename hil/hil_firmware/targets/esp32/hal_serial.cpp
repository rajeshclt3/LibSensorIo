#include "hil_serial.h"
#include "driver/uart.h"
#include "hal/uart_types.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

// Define the port and buffer size
#define HIL_UART_PORT UART_NUM_0
#define BUF_SIZE 256

void hil_serial_init() {
    // 1. Zero-initialize the entire struct to satisfy the compiler and clear all flags/thresholds
    uart_config_t uart_config = {}; 

    // 2. Configure the UART protocol parameters explicitly
    uart_config.baud_rate = 115200;
    uart_config.data_bits = UART_DATA_8_BITS;
    uart_config.parity    = UART_PARITY_DISABLE;
    uart_config.stop_bits = UART_STOP_BITS_1;
    uart_config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uart_config.source_clk = UART_SCLK_DEFAULT; // Use DEFAULT instead of APB for ESP-IDF v5 compatibility

    // Apply the configuration to UART0
    uart_param_config(HIL_UART_PORT, &uart_config);
    
    // 3. Set the pins. UART_PIN_NO_CHANGE uses the default TX/RX pins for UART0.
    uart_set_pin(HIL_UART_PORT, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, 
                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
                 
    // 4. Install the driver with an RX ring buffer to hold incoming bytes
    uart_driver_install(HIL_UART_PORT, BUF_SIZE, 0, 0, NULL, 0);
}

size_t hil_serial_available() {
    size_t length = 0;
    // Ask the driver how many bytes are sitting in the ring buffer
    ESP_ERROR_CHECK(uart_get_buffered_data_len(HIL_UART_PORT, &length));
    return length;
}

char hil_serial_read_char() {
    uint8_t c = 0;
    // Read exactly 1 byte. The '0' timeout means do not block.
    // If we reach this function, hil_serial_available() already confirmed a byte exists.
    uart_read_bytes(HIL_UART_PORT, &c, 1, 0);
    return (char)c;
}

// ---------------------------------------------------------
// Print Helpers (Required by the Handlers and Parser)
// ---------------------------------------------------------

void hil_serial_print(const char* str) {
    // Blast the string back to the PC over the UART TX pin
    uart_write_bytes(HIL_UART_PORT, str, strlen(str));
}

void hil_serial_printf(const char* format, ...) {
    char buffer[128];
    va_list args;
    
    // Safely format the C-string using standard variable arguments
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    hil_serial_print(buffer);
}