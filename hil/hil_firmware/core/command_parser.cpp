#include <string.h>
#include <stdio.h>
#include "hil_serial.h" 

// Forward declaration of our sensor handler (this would normally live in a registry.h file)
extern void execute_ssd1306_action(char* action_and_payload);

void process_incoming_command(char* rx_buffer) {
    // Expected incoming format: CMD:<TARGET>:<ACTION_AND_PAYLOAD>
    // Example: "CMD:SSD1306:DRAW_TEXT:HELLO\n"

    // 1. Sanitize: Strip trailing newlines or carriage returns from the serial terminal
    size_t len = strlen(rx_buffer);
    while (len > 0 && (rx_buffer[len-1] == '\n' || rx_buffer[len-1] == '\r')) {
        rx_buffer[len-1] = '\0';
        len--;
    }

    if (len == 0) return; // Ignore empty lines

    // 2. Extract Prefix ("CMD")
    // strtok replaces the first ':' it finds with a '\0'
    char* prefix = strtok(rx_buffer, ":");
    if (prefix == nullptr || strcmp(prefix, "CMD") != 0) {
        hil_serial_print("ERR:INVALID_PREFIX\n");
        return;
    }

    // 3. Extract Target ("SSD1306")
    // strtok continues from where it left off
    char* target = strtok(NULL, ":");
    if (target == nullptr) {
        hil_serial_print("ERR:MISSING_TARGET\n");
        return;
    }

    // 4. Extract Action & Payload ("DRAW_TEXT:HELLO")
    // We DO NOT use strtok here because the payload itself might contain colons.
    // Instead, we use pointer arithmetic. The target string now has a '\0' at the end 
    // where the colon used to be. The rest of the string starts exactly one byte after that.
    char* action_and_payload = target + strlen(target) + 1;
    
    // Safety check: Make sure we didn't run off the end of the buffer
    if (*action_and_payload == '\0') {
        hil_serial_print("ERR:MISSING_ACTION\n");
        return;
    }

    // 5. The Routing Registry
    // Compare the target string and route to the correct C++ handler
    if (strcmp(target, "SSD1306") == 0) {
        execute_ssd1306_action(action_and_payload);
    }
    /* 
    // Future sensors get added here:
    else if (strcmp(target, "BME280") == 0) {
        execute_bme280_action(action_and_payload);
    }
    else if (strcmp(target, "MPU6050") == 0) {
        execute_mpu6050_action(action_and_payload);
    }
    */
    else {
        hil_serial_print("ERR:UNKNOWN_TARGET\n");
    }
}