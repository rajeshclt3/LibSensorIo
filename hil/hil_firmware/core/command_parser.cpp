#include "bus/IUARTBus.hpp"
#include <cstring>

// The handler now requires the injected UART bus to send its OK/ERR responses
extern void execute_ssd1306_action(char* action_and_payload, sensio::bus::IUARTBus& uart_bus);

void process_incoming_command(char* rx_buffer, sensio::bus::IUARTBus& uart_bus) {
    size_t len = std::strlen(rx_buffer);
    while (len > 0 && (rx_buffer[len-1] == '\n' || rx_buffer[len-1] == '\r')) {
        rx_buffer[len-1] = '\0';
        len--;
    }

    if (len == 0) return;

    char* prefix = std::strtok(rx_buffer, ":");
    if (prefix == nullptr || std::strcmp(prefix, "CMD") != 0) {
        uart_bus.print("ERR:INVALID_PREFIX\n");
        return;
    }

    char* target = std::strtok(nullptr, ":");
    if (target == nullptr) {
        uart_bus.print("ERR:MISSING_TARGET\n");
        return;
    }

    char* action_and_payload = target + std::strlen(target) + 1;
    if (*action_and_payload == '\0') {
        uart_bus.print("ERR:MISSING_ACTION\n");
        return;
    }

    // Route to the correct handler, passing the injected UART dependency
    if (std::strcmp(target, "SSD1306") == 0) {
        execute_ssd1306_action(action_and_payload, uart_bus);
    } 
    else {
        uart_bus.print("ERR:UNKNOWN_TARGET\n");
    }
}