#include "led_effects.h"

namespace {

// level: 0-256
Rgb scale(Rgb c, uint32_t level) {
    const auto ch = [level](uint8_t v) { return static_cast<uint8_t>(v * kLedMaxLevel / 255 * level / 256); };
    return {ch(c.r), ch(c.g), ch(c.b)};
}

}  // namespace

void led_render(LedMode mode, uint32_t ms, Rgb color, Rgb* out, int n) {
    if (mode == LedMode::Sweep) {
        static constexpr uint32_t kTail[] = {256, 110, 45, 16};  // head and tail
        for (int i = 0; i < n; ++i) out[i] = Rgb();
        const int head = static_cast<int>((ms % kLedSweepMs) * n / kLedSweepMs);
        for (int k = 0; k < 4 && k < n; ++k) out[(head - k + n) % n] = scale(color, kTail[k]);
        return;
    }
    uint32_t level = 0;
    if (mode == LedMode::Solid) level = 256;
    if (mode == LedMode::Pulse) {
        const uint32_t half = kLedPulseMs / 2;
        const uint32_t t = ms % kLedPulseMs;
        const uint32_t ramp = (t < half ? t : kLedPulseMs - t) * 256 / half;
        level = 24 + ramp * ramp / 256 * 232 / 256;  // quadratic: looks smoother to the eye
    }
    for (int i = 0; i < n; ++i) out[i] = scale(color, level);
}
