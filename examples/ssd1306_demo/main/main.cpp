#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include <esp_random.h>
#include <driver/i2c.h>
#include <algorithm>
#include <string_view>

#include "Esp32I2cMaster.hpp"
#include "drivers/SSD1306.hpp"

static const char* TAG = "SSD1306_TESTS";

// ==========================================
// HARDWARE CONSTANTS & TYPE SAFETY
// ==========================================
constexpr gpio_num_t I2C_SDA_PIN = GPIO_NUM_21;
constexpr gpio_num_t I2C_SCL_PIN = GPIO_NUM_22;
constexpr uint32_t I2C_FREQ_HZ   = 400000; 

// Eradicate magic numbers for screen dimensions
constexpr uint8_t DISPLAY_WIDTH  = 128;
constexpr uint8_t DISPLAY_HEIGHT = 32;

enum class DemoMode : uint8_t {
    BouncingLine = 1,
    Checkerboard = 2,
    Shapes       = 3,
    StaticNoise  = 4,
    TextMock     = 5
};

constexpr DemoMode ACTIVE_DEMO = DemoMode::Checkerboard;

// ==========================================
// GRAPHICS HELPERS
// ==========================================
static void setPixel(std::span<uint8_t> fb, uint8_t x, uint8_t y, bool on) {
    if (x >= DISPLAY_WIDTH || y >= DISPLAY_HEIGHT) return;
    
    size_t index = (y / 8) * DISPLAY_WIDTH + x;
    if (on) fb[index] |= (1 << (y % 8));
    else    fb[index] &= ~(1 << (y % 8));
}

static void drawRect(std::span<uint8_t> fb, uint8_t x, uint8_t y, uint8_t w, uint8_t h, bool on) {
    for (uint8_t i = x; i < x + w; ++i) {
        setPixel(fb, i, y, on);
        setPixel(fb, i, y + h - 1, on);
    }
    for (uint8_t i = y; i < y + h; ++i) {
        setPixel(fb, x, i, on);
        setPixel(fb, x + w - 1, i, on);
    }
}

static void drawCircle(std::span<uint8_t> fb, int8_t x0, int8_t y0, int8_t r, bool on) {
    int8_t f = 1 - r;
    int8_t ddF_x = 1;
    int8_t ddF_y = -2 * r;
    int8_t x = 0;
    int8_t y = r;

    setPixel(fb, x0, y0 + r, on);
    setPixel(fb, x0, y0 - r, on);
    setPixel(fb, x0 + r, y0, on);
    setPixel(fb, x0 - r, y0, on);

    while (x < y) {
        if (f >= 0) {
            y--;
            ddF_y += 2;
            f += ddF_y;
        }
        x++;
        ddF_x += 2;
        f += ddF_x;
        setPixel(fb, x0 + x, y0 + y, on);
        setPixel(fb, x0 - x, y0 + y, on);
        setPixel(fb, x0 + x, y0 - y, on);
        setPixel(fb, x0 - x, y0 - y, on);
        setPixel(fb, x0 + y, y0 + x, on);
        setPixel(fb, x0 - y, y0 + x, on);
        setPixel(fb, x0 + y, y0 - x, on);
        setPixel(fb, x0 - y, y0 - x, on);
    }
}

// 5x7 ASCII Bitmap Font (Trimmed for brevity, keep your original full array here)
constexpr uint8_t font5x7[96][5] = { /* ... keep original font data ... */ };

static void drawChar(std::span<uint8_t> fb, uint8_t x, uint8_t y, char c, bool on) {
    if (c < 32 || c > 127) return; 
    
    // Strict Y-boundary defensive check
    if (y + 8 > DISPLAY_HEIGHT) return; 
    
    uint8_t font_index = c - 32;
    
    for (uint8_t col = 0; col < 5; ++col) {
        uint8_t line = font5x7[font_index][col];
        for (uint8_t row = 0; row < 8; ++row) {
            if (line & 0x1) {
                setPixel(fb, x + col, y + row, on);
            }
            line >>= 1;
        }
    }
}

static void drawString(std::span<uint8_t> fb, uint8_t x, uint8_t y, std::string_view text, bool on) {
    uint8_t cursor_x = x;
    for (char c : text) {
        if (cursor_x + 5 >= DISPLAY_WIDTH) break; 
        drawChar(fb, cursor_x, y, c, on);
        cursor_x += 6; 
    }
}

// ==========================================
// ERROR HANDLING HELPER
// ==========================================
static void commitFrame(sensio::drivers::SSD1306& display) {
    if (display.update() != sensio::Status::OK) {
        ESP_LOGE(TAG, "I2C Bus Error: Framebuffer update failed!");
        // In a real industrial app, you might trigger an I2C bus reset here
    }
}

// ==========================================
// DEMO FUNCTIONS
// ==========================================

void demo_bouncing_line(sensio::drivers::SSD1306& display, std::span<uint8_t> fb) {
    ESP_LOGI(TAG, "Running Demo 1: Bouncing Line");
    std::fill(fb.begin(), fb.end(), 0x00);
    drawRect(fb, 0, 0, DISPLAY_WIDTH - 1, DISPLAY_HEIGHT, true); 
    
    int8_t line_x = 10;
    int8_t step = 2;

    while (true) {
        for (uint8_t y = 1; y < DISPLAY_HEIGHT - 1; ++y) {
            for (uint8_t x = 1; x < DISPLAY_WIDTH - 2; ++x) setPixel(fb, x, y, false);
        }
        for (uint8_t y = 4; y < DISPLAY_HEIGHT - 4; ++y) {
            setPixel(fb, line_x, y, true);
            setPixel(fb, line_x + 1, y, true);
        }
        
        commitFrame(display); // Unified error checking
        
        line_x += step;
        if (line_x >= DISPLAY_WIDTH - 5 || line_x <= 2) step = -step;
        vTaskDelay(pdMS_TO_TICKS(20)); 
    }
}

void demo_checkerboard(sensio::drivers::SSD1306& display, std::span<uint8_t> fb) {
    ESP_LOGI(TAG, "Running Demo 2: 8x8 Checkerboard Invert");
    bool inverted = false;
    constexpr uint8_t PAGES = DISPLAY_HEIGHT / 8;

    while (true) {
        for (uint8_t page = 0; page < PAGES; ++page) {
            for (uint8_t col = 0; col < DISPLAY_WIDTH; ++col) {
                size_t index = page * DISPLAY_WIDTH + col;
                bool is_filled = ((col / 8) + page) % 2 == 0;
                if (inverted) is_filled = !is_filled;
                fb[index] = is_filled ? 0xFF : 0x00;
            }
        }
        
        commitFrame(display);
        inverted = !inverted;
        vTaskDelay(pdMS_TO_TICKS(1000)); 
    }
}

void demo_shapes(sensio::drivers::SSD1306& display, std::span<uint8_t> fb) {
    ESP_LOGI(TAG, "Running Demo 3: Geometric Shapes");
    
    while (true) {
        std::fill(fb.begin(), fb.end(), 0x00);
        
        // Use the constexpr dimensions to calculate centers dynamically
        uint8_t center_x = DISPLAY_WIDTH / 4;
        uint8_t center_y = DISPLAY_HEIGHT / 2;

        // Draw expanding circles
        drawCircle(fb, center_x, center_y, 5, true);
        drawCircle(fb, center_x, center_y, 10, true);
        drawCircle(fb, center_x, center_y, 15, true);

        // Draw nested rectangles dynamically positioned
        uint8_t rect_start_x = (DISPLAY_WIDTH / 2) + 10;
        drawRect(fb, rect_start_x, 5, 22, 22, true);
        drawRect(fb, rect_start_x + 5, 10, 12, 12, true);
        
        // Line connecting the outer circle to the outer rectangle
        for (uint8_t x = center_x + 15; x < rect_start_x; ++x) {
            setPixel(fb, x, center_y, true);
        }

        commitFrame(display); // Strict error checking
        vTaskDelay(pdMS_TO_TICKS(1000)); 
    }
}

void demo_static_noise(sensio::drivers::SSD1306& display, std::span<uint8_t> fb) {
    ESP_LOGI(TAG, "Running Demo 4: Static Noise (Stress Test)");
    uint32_t frames = 0;
    TickType_t start_tick = xTaskGetTickCount();

    while (true) {
        // Fill framebuffer with hardware random numbers fast
        for (size_t i = 0; i < fb.size(); i += 4) {
            uint32_t rand_val = esp_random();
            fb[i]   = (rand_val >> 0) & 0xFF;
            fb[i+1] = (rand_val >> 8) & 0xFF;
            fb[i+2] = (rand_val >> 16) & 0xFF;
            fb[i+3] = (rand_val >> 24) & 0xFF;
        }
        
        commitFrame(display); // Strict error checking
        
        frames++;
        if (frames % 100 == 0) {
            uint32_t elapsed_ms = (xTaskGetTickCount() - start_tick) * portTICK_PERIOD_MS;
            ESP_LOGI(TAG, "Stress test running: ~%lu FPS", (frames * 1000) / elapsed_ms);
        }
    }
}

void demo_text(sensio::drivers::SSD1306& display, std::span<uint8_t> fb) {
    ESP_LOGI(TAG, "Running Demo 5: Text and Sensor Mock");
    uint32_t simulated_temp = 220; 
    
    while (true) {
        std::fill(fb.begin(), fb.end(), 0x00); 
        
        drawRect(fb, 0, 0, DISPLAY_WIDTH, 11, true); 
        drawString(fb, 2, 2, "SYSTEM STATUS", true);
        
        drawRect(fb, 110, 2, 14, 7, true);
        drawRect(fb, 124, 4, 2, 3, true); 
        drawRect(fb, 112, 4, 10, 3, true); 

        drawString(fb, 0, 16, "Temp:", true);
        
        char temp_str[10];
        // Defensively cast to void to explicitly ignore warning if we aren't handling truncation
        (void)snprintf(temp_str, sizeof(temp_str), "%lu.%lu C", simulated_temp / 10, simulated_temp % 10);
        drawString(fb, 36, 16, temp_str, true);

        drawString(fb, 0, 24, "Status: ONLINE", true);

        commitFrame(display);
        
        simulated_temp++;
        if (simulated_temp > 280) simulated_temp = 220;
        
        vTaskDelay(pdMS_TO_TICKS(500)); 
    }
}

// ==========================================
// MAIN INITIALIZATION
// ==========================================
extern "C" void app_main(void) {
    i2c_config_t conf{};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = I2C_SDA_PIN;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_io_num = I2C_SCL_PIN;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = I2C_FREQ_HZ;

    // In a strict production environment, check these instead of aborting
    if (i2c_param_config(I2C_NUM_0, &conf) != ESP_OK || 
        i2c_driver_install(I2C_NUM_0, conf.mode, 0, 0, 0) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize I2C Hardware!");
        return;
    }

    sensio::platform::espidf::Esp32I2cMaster i2c_bus(
        sensio::platform::espidf::Esp32I2cMaster::Port::I2C_0, 1000
    );
    sensio::drivers::SSD1306 display(i2c_bus);

    if (display.init() != sensio::Status::OK) {
        ESP_LOGE(TAG, "SSD1306 hardware initialization failed! Check wiring.");
        return;
    }

    auto fb = display.getFramebuffer();

    switch (ACTIVE_DEMO) {
        case DemoMode::BouncingLine: demo_bouncing_line(display, fb); break;
        case DemoMode::Checkerboard: demo_checkerboard(display, fb); break;
        case DemoMode::Shapes:       demo_shapes(display, fb); break;
        case DemoMode::StaticNoise:  demo_static_noise(display, fb); break;
        case DemoMode::TextMock:     demo_text(display, fb); break;
        default: ESP_LOGE(TAG, "Invalid demo selected"); break;
    }
}