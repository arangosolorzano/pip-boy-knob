// Tests for sound processing (lib/core/audio_dsp).
#include <unity.h>

#include "audio_dsp.h"

void setUp() {}
void tearDown() {}

void test_tone_respects_amplitude_and_fades() {
    const int n = 4800;
    int peak = 0;
    for (int i = 0; i < n; ++i) {
        const int v = tone_sample(i, n, 48000, 880, 500);
        const int a = v < 0 ? -v : v;
        if (a > peak) peak = a;
    }
    TEST_ASSERT_INT_WITHIN(5, 500, peak);
    TEST_ASSERT_EQUAL_INT(0, tone_sample(0, n, 48000, 880, 500));  // no click at the start or the end
    TEST_ASSERT_INT_WITHIN(5, 0, tone_sample(n - 1, n, 48000, 880, 500));
}
void test_level_ignores_dc_offset() {
    const int16_t dc[] = {300, 300, 300, 300, 300, 300, 300, 300};
    TEST_ASSERT_EQUAL_INT(0, audio_level(dc, 4, 2, 0).peak);
    TEST_ASSERT_EQUAL_INT(0, audio_level(dc, 4, 2, 0).rms);
}
void test_level_reads_one_channel_of_two() {
    const int16_t lr[] = {100, 0, -100, 0, 100, 0, -100, 0};  // signal on the left, right silent
    TEST_ASSERT_EQUAL_INT(100, audio_level(lr, 4, 2, 0).rms);
    TEST_ASSERT_EQUAL_INT(100, audio_level(lr, 4, 2, 0).peak);
    TEST_ASSERT_EQUAL_INT(0, audio_level(lr, 4, 2, 1).rms);
}
void test_level_empty() { TEST_ASSERT_EQUAL_INT(0, audio_level(nullptr, 0, 1, 0).rms); }
void test_gain_reaches_target_with_limit() {
    TEST_ASSERT_EQUAL_INT(512, gain_q8(1000, 2000, 32));   // x2
    TEST_ASSERT_EQUAL_INT(128, gain_q8(4000, 2000, 32));   // x0.5
    TEST_ASSERT_EQUAL_INT(32 * 256, gain_q8(1, 2000, 32));  // silence is not amplified without limit
    TEST_ASSERT_EQUAL_INT(256, gain_q8(0, 2000, 32));
}
void test_apply_gain_saturates() {
    TEST_ASSERT_EQUAL_INT(200, apply_gain(100, 512));
    TEST_ASSERT_EQUAL_INT(32767, apply_gain(30000, 512));
    TEST_ASSERT_EQUAL_INT(-32768, apply_gain(-30000, 512));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_tone_respects_amplitude_and_fades);
    RUN_TEST(test_level_ignores_dc_offset);
    RUN_TEST(test_level_reads_one_channel_of_two);
    RUN_TEST(test_level_empty);
    RUN_TEST(test_gain_reaches_target_with_limit);
    RUN_TEST(test_apply_gain_saturates);
    return UNITY_END();
}
