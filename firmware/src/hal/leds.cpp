#include "leds.h"

#include <Arduino.h>
#include <lvgl.h>
#include <string.h>

#include "pins.h"

namespace {

constexpr int kCount = pins::LED_COUNT;
constexpr uint32_t kFrameMs = 33;
constexpr uint32_t kRmtHz = 10 * 1000 * 1000;  // 0.1 µs per tick

LedMode g_mode = LedMode::Off;
Rgb g_color;
Rgb g_sent[kCount];
bool g_force = true;
uint32_t g_test_until = 0;
rmt_data_t g_symbols[kCount * 24];  // the RMT reads it while sending: do not touch until it finishes

void send(const Rgb* px) {
    int s = 0;
    for (int i = 0; i < kCount; ++i) {
        const uint8_t grb[3] = {px[i].g, px[i].r, px[i].b};
        for (uint8_t byte : grb) {
            for (int bit = 7; bit >= 0; --bit) {
                const bool one = (byte >> bit) & 1;
                rmt_data_t& d = g_symbols[s++];
                d.level0 = 1;
                d.duration0 = one ? 8 : 4;
                d.level1 = 0;
                d.duration1 = one ? 4 : 8;
            }
        }
    }
    rmtWriteAsync(pins::LED_DATA, g_symbols, s);
}

void frame_cb(lv_timer_t*) {
    if (!rmtTransmitCompleted(pins::LED_DATA)) return;
    Rgb px[kCount];
    if (g_test_until && static_cast<int32_t>(g_test_until - millis()) > 0) {
        static constexpr Rgb kTest[] = {{48, 0, 0}, {0, 48, 0}, {0, 0, 48}, {24, 24, 24}};
        for (int i = 0; i < kCount; ++i) px[i] = kTest[i % 4];
    } else {
        g_test_until = 0;
        led_render(g_mode, millis(), g_color, px, kCount);
    }
    if (!g_force && memcmp(px, g_sent, sizeof(px)) == 0) return;
    g_force = false;
    memcpy(g_sent, px, sizeof(px));
    send(px);
}

}  // namespace

bool leds_begin() {
    if (!rmtInit(pins::LED_DATA, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_2, kRmtHz)) {
        Serial.println("[leds] rmtInit FAILED");
        return false;
    }
    const Rgb off[kCount];
    send(off);
    lv_timer_create(frame_cb, kFrameMs, nullptr);
    return true;
}

void leds_set_mode(LedMode mode) { g_mode = mode; }
LedMode leds_mode() { return g_mode; }
void leds_set_color(Rgb color) { g_color = color; }
void leds_test_pattern() { g_test_until = millis() + 5000; }
