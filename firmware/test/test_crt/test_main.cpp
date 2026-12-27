#include <unity.h>
#include <stdint.h>
#include "crt.h"

void setUp() {}
void tearDown() {}

static void fill(uint16_t* px, int n, uint16_t v) { for (int i = 0; i < n; ++i) px[i] = v; }

void test_even_rows_untouched() {
    uint16_t px[4 * 4];
    fill(px, 16, 0xFFFF);
    crt_scanlines(px, 4, 4, 0, 64);
    for (int x = 0; x < 4; ++x) {
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[0 * 4 + x]);
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[2 * 4 + x]);
    }
}

void test_odd_rows_darkened() {
    uint16_t px[4 * 4];
    fill(px, 16, 0xFFFF);
    crt_scanlines(px, 4, 4, 0, 64);
    for (int x = 0; x < 4; ++x) {
        TEST_ASSERT_EQUAL_HEX16(0xBDF7, px[1 * 4 + x]);
        TEST_ASSERT_EQUAL_HEX16(0xBDF7, px[3 * 4 + x]);
    }
}

void test_y0_offset_parity() {
    uint16_t px[2 * 2];
    fill(px, 4, 0xFFFF);
    crt_scanlines(px, 2, 2, 1, 64);
    TEST_ASSERT_EQUAL_HEX16(0xBDF7, px[0]);
    TEST_ASSERT_EQUAL_HEX16(0xBDF7, px[1]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[2]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[3]);
}

void test_strength_zero_noop() {
    uint16_t px[3 * 3];
    for (int i = 0; i < 9; ++i) px[i] = (uint16_t)(0x1234 + i * 0x0101);
    uint16_t orig[9];
    for (int i = 0; i < 9; ++i) orig[i] = px[i];
    crt_scanlines(px, 3, 3, 0, 0);
    TEST_ASSERT_EQUAL_HEX16_ARRAY(orig, px, 9);
}

// --- Old TV noise ---
constexpr int kW = 360, kH = 40;
static uint16_t g_px[kW * kH];
constexpr uint16_t kAmber = 0xFCE0;

static int changed_rows(int from, int to, uint16_t base) {
    int n = 0;
    for (int i = from * kW; i < to * kW; ++i) n += g_px[i] != base;
    return n;
}

void test_no_noise_changes_nothing() {
    fill(g_px, kW * kH, 0x1000);
    uint32_t rnd = 1;
    crt_noise(g_px, kW, kH, 0, CrtNoise(), kAmber, rnd);
    TEST_ASSERT_EQUAL(0, changed_rows(0, kH, 0x1000));
}
void test_grain_is_sparse_and_keeps_the_theme_colour() {
    fill(g_px, kW * kH, 0);
    uint32_t rnd = 1;
    CrtNoise n;
    n.grain = 64;
    crt_noise(g_px, kW, kH, 0, n, kAmber, rnd);
    const int changed = changed_rows(0, kH, 0);
    TEST_ASSERT_GREATER_THAN(kW * kH / 100, changed);
    TEST_ASSERT_LESS_THAN(kW * kH / 4, changed);
    for (uint16_t c : g_px) TEST_ASSERT_EQUAL(0, c & 0x1F);  // amber has no blue: neither has its noise
}
void test_grain_differs_between_frames() {
    uint32_t rnd = 1;
    CrtNoise n;
    n.grain = 64;
    static uint16_t first[kW * kH];
    fill(g_px, kW * kH, 0);
    crt_noise(g_px, kW, kH, 0, n, kAmber, rnd);
    for (int i = 0; i < kW * kH; ++i) first[i] = g_px[i];
    fill(g_px, kW * kH, 0);
    crt_noise(g_px, kW, kH, 0, n, kAmber, rnd);
    int different = 0;
    for (int i = 0; i < kW * kH; ++i) different += first[i] != g_px[i];
    TEST_ASSERT_GREATER_THAN(100, different);
}
void test_band_stays_in_its_rows() {  // the buffer starts at y 100 and the band takes 110-119
    fill(g_px, kW * kH, 0);
    uint32_t rnd = 1;
    CrtNoise n;
    n.band_y = 110;
    n.band_h = 10;
    n.band_grain = 128;
    crt_noise(g_px, kW, kH, 100, n, kAmber, rnd);
    TEST_ASSERT_EQUAL(0, changed_rows(0, 10, 0));
    TEST_ASSERT_GREATER_THAN(100, changed_rows(10, 20, 0));
    TEST_ASSERT_EQUAL(0, changed_rows(20, kH, 0));
}
void test_band_shifts_the_picture() {
    const int shifts[] = {5, -5};
    for (int shift : shifts) {
        fill(g_px, kW * kH, 0);
        g_px[3 * kW + 50] = g_px[20 * kW + 50] = kAmber;
        uint32_t rnd = 1;
        CrtNoise n;
        n.band_y = 0;
        n.band_h = 10;
        n.shift = shift;
        crt_noise(g_px, kW, kH, 0, n, kAmber, rnd);
        TEST_ASSERT_EQUAL_HEX16(0, g_px[3 * kW + 50]);
        TEST_ASSERT_EQUAL_HEX16(kAmber, g_px[3 * kW + 50 + shift]);
        TEST_ASSERT_EQUAL_HEX16(kAmber, g_px[20 * kW + 50]);
    }
}
void test_glitch_moves_only_its_strip_and_leaves_an_echo() {
    fill(g_px, kW * kH, 0);
    g_px[3 * kW + 50] = g_px[20 * kW + 50] = kAmber;
    uint32_t rnd = 1;
    CrtNoise n;
    n.slice[0] = {100, 10, 8};
    TEST_ASSERT_TRUE(n.active());
    crt_noise(g_px, kW, kH, 100, n, kAmber, rnd);
    TEST_ASSERT_EQUAL_HEX16(kAmber, g_px[3 * kW + 58]);
    const uint16_t echo = g_px[3 * kW + 50];
    TEST_ASSERT_TRUE(echo != 0 && echo >> 11 < kAmber >> 11);
    TEST_ASSERT_EQUAL(0, echo & 0x1F);  // no blue
    TEST_ASSERT_EQUAL_HEX16(kAmber, g_px[20 * kW + 50]);
    TEST_ASSERT_EQUAL(1, changed_rows(10, kH, 0));
}
void test_glitch_is_rare_short_and_small() {
    CrtNoiseClock clock(4321);
    int glitches = 0, frames = 0;
    bool was = false;
    for (uint32_t t = 0; t < 1200000; t += 33) {
        const CrtNoise n = clock.update(t, 64);
        if (n.glitch() && !was) ++glitches, frames = 0;
        if (n.glitch()) {
            TEST_ASSERT_LESS_THAN(12, ++frames);  // under 0.4 s
            int rows = 0;
            for (const CrtSlice& s : n.slice) {
                TEST_ASSERT_TRUE(s.shift >= -14 && s.shift <= 14);
                rows += s.h;
            }
            TEST_ASSERT_LESS_THAN(120, rows);  // never the whole picture
        }
        was = n.glitch();
    }
    TEST_ASSERT_TRUE(glitches >= 15 && glitches <= 60);  // 20 minutes
}
void test_noise_is_occasional_and_irregular() {
    CrtNoiseClock clock(1234);
    uint32_t start = 0, end = 0, longest = 0, shortest_gap = UINT32_MAX, longest_gap = 0, on = 0;
    int bursts = 0;
    bool was = false;
    for (uint32_t t = 0; t < 600000; t += 33) {
        const bool active = clock.update(t, 64).active();
        on += active;
        if (active && !was) {
            if (bursts++) {
                if (t - end < shortest_gap) shortest_gap = t - end;
                if (t - end > longest_gap) longest_gap = t - end;
            }
            start = t;
        }
        if (!active && was) {
            end = t;
            if (t - start > longest) longest = t - start;
        }
        was = active;
    }
    TEST_ASSERT_GREATER_THAN(70, bursts);
    TEST_ASSERT_LESS_THAN(200, bursts);
    TEST_ASSERT_LESS_THAN(1100, longest);
    TEST_ASSERT_GREATER_THAN(1900, shortest_gap);
    TEST_ASSERT_GREATER_THAN(shortest_gap * 2, longest_gap);
    TEST_ASSERT_LESS_THAN(600000 / 33 * 15 / 100, on);  // under 15% of the time
}
void test_crt_at_zero_turns_the_noise_off() {
    CrtNoiseClock clock(1234);
    for (uint32_t t = 0; t < 120000; t += 33) TEST_ASSERT_FALSE(clock.update(t, 0).active());
}

// The bright line that crosses the screen from top to bottom.
void test_sweep_is_irregular_but_moderate() {
    uint32_t rnd = 77;
    bool height_seen[16] = {};
    int heights = 0;
    uint32_t min_pause = UINT32_MAX, max_pause = 0, min_time = UINT32_MAX, max_time = 0;
    for (int i = 0; i < 500; ++i) {
        const CrtSweep s = crt_next_sweep(rnd);
        TEST_ASSERT_TRUE(s.height >= 2 && s.height <= 10);
        heights += !height_seen[s.height];
        height_seen[s.height] = true;
        if (s.pause_ms < min_pause) min_pause = s.pause_ms;
        if (s.pause_ms > max_pause) max_pause = s.pause_ms;
        if (s.travel_ms < min_time) min_time = s.travel_ms;
        if (s.travel_ms > max_time) max_time = s.travel_ms;
    }
    TEST_ASSERT_EQUAL(9, heights);
    TEST_ASSERT_TRUE(min_pause >= 4000 && min_pause < 6000);
    TEST_ASSERT_TRUE(max_pause <= 20000 && max_pause > 18000);
    TEST_ASSERT_TRUE(min_time >= 1800 && max_time <= 4500 && max_time > 2 * min_time);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_even_rows_untouched);
    RUN_TEST(test_odd_rows_darkened);
    RUN_TEST(test_y0_offset_parity);
    RUN_TEST(test_strength_zero_noop);
    RUN_TEST(test_no_noise_changes_nothing);
    RUN_TEST(test_grain_is_sparse_and_keeps_the_theme_colour);
    RUN_TEST(test_grain_differs_between_frames);
    RUN_TEST(test_band_stays_in_its_rows);
    RUN_TEST(test_band_shifts_the_picture);
    RUN_TEST(test_glitch_moves_only_its_strip_and_leaves_an_echo);
    RUN_TEST(test_glitch_is_rare_short_and_small);
    RUN_TEST(test_noise_is_occasional_and_irregular);
    RUN_TEST(test_crt_at_zero_turns_the_noise_off);
    RUN_TEST(test_sweep_is_irregular_but_moderate);
    return UNITY_END();
}
