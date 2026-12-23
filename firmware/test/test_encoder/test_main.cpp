// Tests for the knob: decoder of the two switches (lib/core/switch_knob) and accumulator
// of pulses → steps (lib/core/encoder_accum).
#include <unity.h>

#include "encoder_accum.h"
#include "switch_knob.h"

void setUp() {}
void tearDown() {}

// Feeds n equal samples to the decoder and returns the sum of steps.
static int feed_samples(SwitchKnobDecoder& dec, bool a_high, bool b_high, int n) {
    int steps = 0;
    for (int i = 0; i < n; ++i) steps += dec.sample(a_high, b_high);
    return steps;
}

// One click: low pulse on one channel (n_low samples) and back to rest (n_high samples).
static int click(SwitchKnobDecoder& dec, bool on_a, int n_low = 5, int n_high = 5) {
    int steps = feed_samples(dec, !on_a, on_a, n_low);
    steps += feed_samples(dec, true, true, n_high);
    return steps;
}

void test_single_detent_cw() {
    EncoderAccum acc(4);
    TEST_ASSERT_EQUAL_INT(1, acc.feed(4));
}

void test_partial_no_step() {
    EncoderAccum acc(4);
    TEST_ASSERT_EQUAL_INT(0, acc.feed(3));
}

void test_fast_spin_no_loss() {
    EncoderAccum acc(4);
    TEST_ASSERT_EQUAL_INT(10, acc.feed(40));
}

// Reversing halfway through a click gives no steps until the opposite click is reached (−4), nor duplicate steps
// when returning to the starting one (0).
void test_reverse_mid_detent() {
    EncoderAccum acc(4);
    TEST_ASSERT_EQUAL_INT(0, acc.feed(3));
    TEST_ASSERT_EQUAL_INT(0, acc.feed(1));
    TEST_ASSERT_EQUAL_INT(0, acc.feed(-3));
    TEST_ASSERT_EQUAL_INT(-1, acc.feed(-4));
    TEST_ASSERT_EQUAL_INT(1, acc.feed(0));
}

void test_ccw() {
    EncoderAccum acc(4);
    TEST_ASSERT_EQUAL_INT(-2, acc.feed(-8));
}

// The 16-bit counter goes from 32767 to −32768: that is 1 count, not 65535.
void test_wraparound() {
    EncoderAccum acc(4);
    TEST_ASSERT_EQUAL_INT(8191, acc.feed(32764));  // places the counter near the limit
    TEST_ASSERT_EQUAL_INT(0, acc.feed(32767));
    TEST_ASSERT_EQUAL_INT(1, acc.feed(-32768));
    TEST_ASSERT_EQUAL_INT(1, acc.feed(-32764));
    TEST_ASSERT_EQUAL_INT(-2, acc.feed(32764));  // and back again
}

// Contact bounce at rest on a click: ±1 count never gives steps.
void test_jitter_at_detent_no_steps() {
    EncoderAccum acc(4);
    const int raws[] = {1, 0, 1, 0, -1, 0, -1, 0, 1, 0};
    for (int raw : raws) TEST_ASSERT_EQUAL_INT(0, acc.feed(raw));
}

void test_two_counts_per_detent() {
    EncoderAccum acc(2);
    TEST_ASSERT_EQUAL_INT(1, acc.feed(2));
    TEST_ASSERT_EQUAL_INT(0, acc.feed(3));
    TEST_ASSERT_EQUAL_INT(1, acc.feed(4));
}

// --- Two-switch knob (pulses on A = clockwise, on B = counterclockwise) ---

void test_switch_idle_no_steps() {
    SwitchKnobDecoder dec;
    TEST_ASSERT_EQUAL_INT(0, feed_samples(dec, true, true, 100));
}

void test_switch_click_a_is_plus_one() {
    SwitchKnobDecoder dec;
    feed_samples(dec, true, true, 5);
    TEST_ASSERT_EQUAL_INT(1, click(dec, true));
}

void test_switch_click_b_is_minus_one() {
    SwitchKnobDecoder dec;
    feed_samples(dec, true, true, 5);
    TEST_ASSERT_EQUAL_INT(-1, click(dec, false));
}

// The step counts on release, not while the contact is still closed.
void test_switch_counts_on_release() {
    SwitchKnobDecoder dec;
    feed_samples(dec, true, true, 5);
    TEST_ASSERT_EQUAL_INT(0, feed_samples(dec, false, true, 100));
    TEST_ASSERT_EQUAL_INT(1, feed_samples(dec, true, true, 5));
}

// Bounces of 1–2 low samples are not clicks.
void test_switch_short_bounce_ignored() {
    SwitchKnobDecoder dec;
    feed_samples(dec, true, true, 5);
    TEST_ASSERT_EQUAL_INT(0, click(dec, true, 1));
    TEST_ASSERT_EQUAL_INT(0, click(dec, true, 2));
    TEST_ASSERT_EQUAL_INT(0, click(dec, false, 2));
}

// A high spike in the middle of the pulse does not split the click in two.
void test_switch_glitch_during_press_counts_once() {
    SwitchKnobDecoder dec;
    feed_samples(dec, true, true, 5);
    int steps = feed_samples(dec, false, true, 5);
    steps += feed_samples(dec, true, true, 1);
    steps += feed_samples(dec, false, true, 5);
    steps += feed_samples(dec, true, true, 5);
    TEST_ASSERT_EQUAL_INT(1, steps);
}

// Fast turn: clicks with the minimum debounce (3 samples low, 3 high) are not lost.
void test_switch_fast_spin_no_loss() {
    SwitchKnobDecoder dec;
    feed_samples(dec, true, true, 5);
    int steps = 0;
    for (int i = 0; i < 30; ++i) steps += click(dec, true, 3, 3);
    TEST_ASSERT_EQUAL_INT(30, steps);
}

// If a contact is already closed at boot, releasing it gives no phantom step.
void test_switch_starts_pressed_no_spurious_step() {
    SwitchKnobDecoder dec;
    TEST_ASSERT_EQUAL_INT(0, feed_samples(dec, false, true, 10));
    TEST_ASSERT_EQUAL_INT(0, feed_samples(dec, true, true, 10));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_single_detent_cw);
    RUN_TEST(test_partial_no_step);
    RUN_TEST(test_fast_spin_no_loss);
    RUN_TEST(test_reverse_mid_detent);
    RUN_TEST(test_ccw);
    RUN_TEST(test_wraparound);
    RUN_TEST(test_jitter_at_detent_no_steps);
    RUN_TEST(test_two_counts_per_detent);
    RUN_TEST(test_switch_idle_no_steps);
    RUN_TEST(test_switch_click_a_is_plus_one);
    RUN_TEST(test_switch_click_b_is_minus_one);
    RUN_TEST(test_switch_counts_on_release);
    RUN_TEST(test_switch_short_bounce_ignored);
    RUN_TEST(test_switch_glitch_during_press_counts_once);
    RUN_TEST(test_switch_fast_spin_no_loss);
    RUN_TEST(test_switch_starts_pressed_no_spurious_step);
    return UNITY_END();
}
