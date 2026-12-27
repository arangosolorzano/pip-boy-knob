#include "touch.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/i2c_master.h>
#include <esp_lcd_panel_io.h>
#include <lvgl.h>

// CST816S driver from ESP32_Display_Panel ("port" C layer). Its TouchCST816S class is not used because
// on ESP-IDF 5.x its I2C bus uses the old I2C driver, incompatible with Wire (new driver).
#include "drivers/touch/port/esp_lcd_touch_cst816s.h"

#include "display.h"
#include "pins.h"

namespace {

constexpr uint32_t kI2cHz = 400 * 1000;
constexpr uint16_t kSize = 360;
constexpr uint32_t kReadPeriodMs = 10;  // fine sampling: the start point decides SwipeUpFromBottom

esp_lcd_touch_handle_t g_tp = nullptr;
volatile bool g_irq = false;
bool g_pressed = false;
int g_x0 = 0, g_y0 = 0, g_x = 0, g_y = 0;
uint32_t g_t0 = 0;
void (*g_gesture_cb)(Gesture, int, int) = nullptr;
bool g_private = false;

void IRAM_ATTR on_touch_irq(esp_lcd_touch_handle_t) { g_irq = true; }

void read_cb(lv_indev_t*, lv_indev_data_t* data) {
    bool touched = false;
    uint16_t x = 0, y = 0;
    // The CST816 sleeps without a finger and does not answer on I2C: it is only read after its INT or with a finger down.
    if (g_irq || g_pressed) {
        g_irq = false;
        uint8_t n = 0;
        if (esp_lcd_touch_read_data(g_tp) == ESP_OK) {
            touched = esp_lcd_touch_get_coordinates(g_tp, &x, &y, nullptr, &n, 1) && n > 0;
        }
        // At the edge the CST816 can report 360; the screen goes from 0 to 359.
        if (x >= kSize) x = kSize - 1;
        if (y >= kSize) y = kSize - 1;
    }
    const uint32_t now = millis();
    if (touched) {
        if (!g_pressed) {
            g_pressed = true;
            g_x0 = x;
            g_y0 = y;
            g_t0 = now;
        }
        g_x = x;
        g_y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        if (g_pressed) {
            g_pressed = false;
            const uint32_t dur = now - g_t0;
            const Gesture g = classify_gesture(g_x0, g_y0, g_x, g_y, dur);
            if (!g_private) Serial.printf("[touch] %d,%d -> %d,%d %u ms: %s\n", g_x0, g_y0, g_x, g_y, (unsigned)dur, gesture_name(g));
            if (g_gesture_cb) g_gesture_cb(g, g_x0, g_y0);
        }
        data->state = LV_INDEV_STATE_RELEASED;
    }
    data->point.x = g_x;
    data->point.y = g_y;
}

}  // namespace

void touch_set_private(bool on) { g_private = on; }

bool touch_begin() {
    // Wire creates the bus (new I2C driver); the touch controller and the DRV2605 share it.
    if (!Wire.begin(pins::TP_SDA, pins::TP_SCL, kI2cHz)) {
        Serial.println("[touch] Wire.begin FAILED");
        return false;
    }
    i2c_master_bus_handle_t bus = nullptr;
    if (i2c_master_get_bus_handle(I2C_NUM_0, &bus) != ESP_OK || bus == nullptr) {
        Serial.println("[touch] I2C bus handle FAILED");
        return false;
    }

    // Same configuration as the factory firmware: 0x15, 400 kHz, control phase disabled.
    esp_lcd_panel_io_i2c_config_t io_cfg = {};
    io_cfg.dev_addr = ESP_LCD_TOUCH_IO_I2C_CST816S_ADDRESS;
    io_cfg.control_phase_bytes = 1;
    io_cfg.dc_bit_offset = 0;
    io_cfg.lcd_cmd_bits = 8;
    io_cfg.flags.disable_control_phase = 1;
    io_cfg.scl_speed_hz = kI2cHz;
    esp_lcd_panel_io_handle_t io = nullptr;
    if (esp_lcd_new_panel_io_i2c_v2(bus, &io_cfg, &io) != ESP_OK) {
        Serial.println("[touch] panel IO FAILED");
        return false;
    }

    esp_lcd_touch_config_t tp_cfg = {};
    tp_cfg.x_max = kSize;
    tp_cfg.y_max = kSize;
    tp_cfg.rst_gpio_num = static_cast<gpio_num_t>(pins::TP_RST);
    tp_cfg.int_gpio_num = static_cast<gpio_num_t>(pins::TP_INT);
    tp_cfg.levels.reset = 0;
    tp_cfg.levels.interrupt = 0;  // INT active low
    tp_cfg.interrupt_callback = on_touch_irq;
    if (esp_lcd_touch_new_i2c_cst816s(io, &tp_cfg, &g_tp) != ESP_OK) {
        Serial.println("[touch] CST816S init FAILED");
        return false;
    }

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, read_cb);
    lv_indev_set_display(indev, display_get());
    lv_timer_set_period(lv_indev_get_read_timer(indev), kReadPeriodMs);
    return true;
}

void touch_set_gesture_cb(void (*cb)(Gesture, int, int)) { g_gesture_cb = cb; }
