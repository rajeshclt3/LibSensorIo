# Building a Bare-Metal Graphics Engine for the SSD1306

When developing a C++ driver for an embedded display, establishing communication with the chip is only half the battle. The next step is translating human-readable 2D coordinates (X, Y) into the specific 1D memory format the hardware expects, and proving that the I2C bus can handle high-speed data transfers without crashing.

This tutorial breaks down the logic behind the custom `main.cpp` test suite we built, explaining exactly how we draw shapes, render text, and stress-test the hardware using zero dynamic memory allocation.

---

## 1. The Core Engine: The `setPixel` Logic

Everything drawn on the screen—lines, circles, and text—relies on a single foundational function: `setPixel()`. 

The SSD1306 does not treat the screen as a simple 2D grid of pixels. Instead, it groups the 32 rows into **4 horizontal "Pages"**. Each Page is 128 columns wide and 8 pixels tall. Every byte (8 bits) we send to the display represents a single vertical column of 8 pixels within one of these pages.

To turn on a specific (X, Y) coordinate, we have to find exactly which byte it belongs to in our 512-byte 1D `std::span`, and then manipulate a single bit within that byte.

cpp
static void setPixel(std::span<uint8_t> fb, uint8_t x, uint8_t y, bool on) {
    if (x >= 128 || y >= 32) return; // Bounds safety check

    // 1. Find the correct byte (index)
    size_t index = (y / 8) * 128 + x;
    
    // 2. Find the correct bit inside that byte
    uint8_t bit_mask = 1 << (y % 8);

    // 3. Turn it on (OR) or off (AND NOT)
    if (on) fb[index] |= bit_mask;
    else    fb[index] &= ~bit_mask;
}

## Why we did it this way:

Instead of sending a new I2C command every time we want to draw a dot, we perform all the math locally on the ESP32 in a stack-allocated C++ array. Once the drawing is complete, we blast the entire 512-byte array to the screen at once. This is called "Framebuffer Rendering," and it is vastly faster and prevents screen flickering.

## 2. Demo 1: The Bouncing Line (Validating Framerate & Flicker)
The Idea: Create a smooth animation of a vertical line bouncing back and forth inside a static box.
What it Tests: Frame clearing efficiency and visual tearing.

When animating on embedded screens, a common mistake is clearing the entire screen (std::fill(fb.begin(), fb.end(), 0)) every frame. This takes unnecessary CPU cycles and causes a noticeable flicker.

### The Implementation:
Instead of wiping the whole array, our loop only clears the interior of the box, deliberately leaving the border pixels (x=0 and x=127) untouched in memory. We then draw the line at its new position and call display.update(). This proves our driver can sustain a smooth ~50 FPS animation without visual tearing.


## 3. Demo 2: Checkerboard Invert (Validating Hardware Alignment)
The Idea: Draw an alternating 1-pixel grid across the entire screen, then swap the black/white pixels every second.
What it Tests: Dead pixels, shifted memory columns, and data corruption.

### The Implementation:
We fill the framebuffer with two specific hexadecimal patterns:

0xAA (Binary: 10101010)

0x55 (Binary: 01010101)

C++


uint8_t pattern = (i % 2 == 0) ? 0xAA : 0x55;
By alternating these patterns across the columns, we create a perfect 1x1 pixel checkerboard.
Why we did it this way: If our memory initialization (the 0xDA COM pins command) was wrong, or if our array math had an off-by-one error, this checkerboard would instantly appear distorted, misaligned, or chopped in half. It is the definitive proof that our memory perfectly maps to the physical glass.


## 4. Demo 3: Geometric Shapes (Validating Algorithm Math)
The Idea: Draw circles and nested rectangles.
What it Tests: Cross-page coordinate math.

Drawing a circle requires plotting pixels that constantly cross the boundaries of the OLED's 8-pixel "Pages". If our setPixel math was flawed, circles would look like jagged puzzle pieces.

### The Implementation:
We implemented Bresenham's Circle Algorithm. It uses only integer addition, subtraction, and bit-shifting. It requires zero floating-point math (no sin() or cos()), making it incredibly lightweight for microcontrollers. By drawing expanding circles, we prove our pixel manipulation can seamlessly traverse page boundaries.


## 5. Demo 4: Static Noise (Stress Testing the I2C Bus)
The Idea: Fill the screen with random pixels as fast as the ESP32 can process them.
What it Tests: I2C bus stability and error propagation.

### The Implementation:
We use the hardware random number generator (esp_random()) to fill the framebuffer and immediately push it to the bus in a tight loop. We also measure the frames-per-second (FPS) using FreeRTOS tick counts.

Why we did it this way: High-speed, continuous I2C transmissions can sometimes cause bus collisions, dropped acknowledgments (NACKs), or watchdog timeouts. By running this stress test, we ensure that our II2CBus abstraction and the ESP-IDF hardware layer are robust. If the bus locks up, our driver's error handling (sensio::Status::BUS_ERROR) will catch it rather than crashing the whole system.


## 6. Demo 5: Text & Sensor Mock (Validating Bitmap Fonts)
The Idea: Recreate a standard industrial dashboard with a status bar and real-time sensor readouts.
What it Tests: Text rendering and zero-allocation string manipulation.

Embedded systems generally do not have enough RAM or filesystem access to use TrueType (.ttf) fonts.

### The Implementation:

The Bitmap Font: We hardcoded a 5x7 pixel font into a constexpr 2D array. This forces the compiler to store the font directly in the ESP32's flash memory, utilizing exactly zero bytes of RAM.

Drawing Characters: To draw a letter (like 'A'), we look up its 5 bytes in the font array. We then use bit-shifting (line >>= 1) to read each byte bit-by-bit, calling setPixel if the bit is a 1.

Zero-Allocation Strings: We use modern C++17 std::string_view to pass string literals into the driver without triggering heap allocations. We also use standard snprintf for numbers instead of std::to_string(), ensuring no hidden dynamic memory fragments our microcontroller's RAM.