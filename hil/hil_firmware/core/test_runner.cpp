#include "hil_serial.h"
#include <stdint.h>

// Forward declaration of the parser we just wrote
extern void process_incoming_command(char* rx_buffer);

// Statically allocated: Lives in the BSS segment, not on the stack or heap.
#define RX_MAX_LEN 128
static char rx_buffer[RX_MAX_LEN];
static uint16_t rx_index = 0;

void hil_poll_serial() {
    // hil_serial_available() is a hardware-specific function implemented 
    // in your targets/ folder. It returns the number of bytes waiting.
    while (hil_serial_available() > 0) {
        
        // Pull one byte from the hardware register
        char c = hil_serial_read_char(); 

        // 1. End of Command detected
        if (c == '\n' || c == '\r') {
            // Only process if the buffer isn't empty
            if (rx_index > 0) {
                // Null-terminate the array to make it a valid C-string
                rx_buffer[rx_index] = '\0'; 
                
                // Route to the parser
                process_incoming_command(rx_buffer);
                
                // Reset the index for the next incoming command
                rx_index = 0; 
            }
        } 
        
        // 2. Buffer Overflow Protection
        else if (rx_index >= (RX_MAX_LEN - 1)) {
            // The PC sent a string longer than 128 bytes without a newline.
            // Flush the buffer to prevent memory corruption.
            hil_serial_print("ERR:BUFFER_OVERFLOW\n");
            rx_index = 0; 
        } 
        
        // 3. Normal character, append it to the buffer
        else {
            rx_buffer[rx_index] = c;
            rx_index++;
        }
    }
}