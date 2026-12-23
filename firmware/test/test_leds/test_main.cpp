// Tests for the RGB strip effects (lib/core/led_effects).
#include <unity.h>

#include "led_effects.h"

void setUp() {}
void tearDown() {}

namespace {
constexpr int kN = 12;
constexpr Rgb kColor{250, 100, 0};
int sum(const Rgb& c) { return c.r + c.g + c.b; }
}  // namespace

void test_off_is_black() {
    Rgb px[kN];
    for (Rgb& p : px) p = {9, 9, 9};
    led_render(LedMode::Off, 1234, kColor, px, kN);
    for (const Rgb& p : px) TEST_ASSERT_EQUAL_INT(0, sum(p));
}
void test_solid_is_uniform_keeps_hue_and_ignores_time() {
    Rgb a[kN], b[kN];
    led_render(LedMode::Solid, 0, kColor, a, kN);
    led_render(LedMode::Solid, 777, kColor, b, kN);
    for (int i = 0; i < kN; ++i) {
        TEST_ASSERT_EQUAL_INT(sum(a[0]), sum(a[i]));
        TEST_ASSERT_EQUAL_INT(sum(a[0]), sum(b[i]));
    }
    TEST_ASSERT_TRUE(a[0].r > a[0].g && a[0].g > 0 && a[0].b == 0);
}
void test_brightness_cap_limits_current() {  // 12 LEDs at full power would draw ~700 mA from an 800 mAh battery
    Rgb px[kN];
    const LedMode modes[] = {LedMode::Solid, LedMode::Pulse, LedMode::Sweep};
    for (LedMode m : modes) {
        for (uint32_t t = 0; t < 6000; t += 50) {
            led_render(m, t, {255, 255, 255}, px, kN);
            for (const Rgb& p : px) TEST_ASSERT_TRUE(p.r <= kLedMaxLevel && p.g <= kLedMaxLevel && p.b <= kLedMaxLevel);
        }
    }
}
void test_pulse_breathes_and_repeats() {
    Rgb a[kN], b[kN], c[kN];
    led_render(LedMode::Pulse, 0, kColor, a, kN);
    led_render(LedMode::Pulse, kLedPulseMs / 2, kColor, b, kN);
    led_render(LedMode::Pulse, kLedPulseMs, kColor, c, kN);
    TEST_ASSERT_TRUE(sum(b[0]) > 4 * sum(a[0]));
    TEST_ASSERT_TRUE(sum(a[0]) > 0);
    TEST_ASSERT_EQUAL_INT(sum(a[0]), sum(c[0]));
    TEST_ASSERT_EQUAL_INT(sum(b[0]), sum(b[kN - 1]));
}
void test_sweep_head_moves_with_fading_tail() {
    Rgb px[kN];
    led_render(LedMode::Sweep, 0, kColor, px, kN);
    TEST_ASSERT_TRUE(sum(px[0]) > sum(px[kN - 1]));
    TEST_ASSERT_TRUE(sum(px[kN - 1]) > sum(px[kN - 2]));
    TEST_ASSERT_EQUAL_INT(0, sum(px[1]));
    led_render(LedMode::Sweep, kLedSweepMs / 2, kColor, px, kN);
    TEST_ASSERT_TRUE(sum(px[kN / 2]) > sum(px[kN / 2 - 1]));
    TEST_ASSERT_EQUAL_INT(0, sum(px[0]));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_off_is_black);
    RUN_TEST(test_solid_is_uniform_keeps_hue_and_ignores_time);
    RUN_TEST(test_brightness_cap_limits_current);
    RUN_TEST(test_pulse_breathes_and_repeats);
    RUN_TEST(test_sweep_head_moves_with_fading_tail);
    return UNITY_END();
}
