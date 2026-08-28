#include "bus/IUARTBus.hpp"
#include <span>
#include <cstdint>

// Forward declaration of the updated parser
extern void process_incoming_command(char* rx_buffer, sensio::bus::IUARTBus& uart_bus);

#define RX_MAX_LEN 128
static char rx_buffer[RX_MAX_LEN];
static uint16_t rx_index = 0;

void hil_poll_serial(sensio::bus::IUARTBus& uart_bus) {
    while (uart_bus.available() > 0) {
        
        // Stack-allocated buffer for a single byte to satisfy std::span requirement[cite: 7]
        uint8_t byte_in = 0;
        size_t bytes_read = 0;
        
        sensio::Status status = uart_bus.read(std::span<uint8_t>(&byte_in, 1), bytes_read);
        
        if (status != sensio::Status::OK || bytes_read == 0) {
            break; // Hardware error or empty buffer, yield back to main loop
        }

        char c = static_cast<char>(byte_in);

        // 1. End of Command detected
        if (c == '\n' || c == '\r') {
            if (rx_index > 0) {
                rx_buffer[rx_index] = '\0'; 
                
                // Pass the injected bus down to the parser
                process_incoming_command(rx_buffer, uart_bus);
                
                rx_index = 0; 
            }
        } 
        // 2. Buffer Overflow Protection
        else if (rx_index >= (RX_MAX_LEN - 1)) {
            uart_bus.print("ERR:BUFFER_OVERFLOW\n");
            rx_index = 0; 
        } 
        // 3. Normal character append
        else {
            rx_buffer[rx_index] = c;
            rx_index++;
        }
    }
}