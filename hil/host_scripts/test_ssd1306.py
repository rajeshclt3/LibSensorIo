import pytest
import serial
import time

# Update this to match your ESP32's active port
PORT = '/dev/ttyUSB0' 
BAUD = 115200

@pytest.fixture(scope="module")
def hil_board():
    # Open the serial connection to the ESP32
    board = serial.Serial(port=PORT, baudrate=BAUD, timeout=2.0)

    # The ESP32 reboots when a serial connection is opened over USB. 
    # Wait 2 seconds for the bootloader and FreeRTOS to finish initializing.
    time.sleep(2) 

    # Flush any bootup text (like ESP-IDF boot logs) from the buffer
    board.reset_input_buffer() 

    yield board

    # Clean up and close the port after tests finish
    board.close()

def test_ssd1306_initialization(hil_board):
    """Send the INIT command and assert the hardware ACKs the I2C probe."""
    hil_board.write(b"CMD:SSD1306:INIT\n")

    response = hil_board.readline().decode('utf-8').strip()
    assert response == "OK", f"Expected 'OK', got '{response}'"

def test_ssd1306_framebuffer_write(hil_board):
    """Send the DRAW_TEXT command and assert the hardware ACKs the data payload."""
    hil_board.write(b"CMD:SSD1306:DRAW_TEXT:HIL_TEST\n")

    response = hil_board.readline().decode('utf-8').strip()
    assert response == "OK", f"Expected 'OK', got '{response}'"