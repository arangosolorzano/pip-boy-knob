#pragma once
#include <stdint.h>

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
    constexpr Rgb() = default;
    constexpr Rgb(uint8_t r_, uint8_t g_, uint8_t b_) : r(r_), g(g_), b(b_) {}
};

enum class LedMode : uint8_t { Off, Solid, Pulse, Sweep, Count };

constexpr uint8_t kLedMaxLevel = 64;     // per-channel cap: limits battery drain
constexpr uint32_t kLedPulseMs = 3000;   // one breath
constexpr uint32_t kLedSweepMs = 1800;   // one turn

// Computes the n LEDs of the effect at time ms. color goes from 0 to 255 and comes out scaled to kLedMaxLevel.
void led_render(LedMode mode, uint32_t ms, Rgb color, Rgb* out, int n);
