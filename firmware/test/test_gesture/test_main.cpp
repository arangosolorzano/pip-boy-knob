// Tests for the touch gesture classifier (lib/core/gesture).
#include <unity.h>

#include "gesture.h"

void setUp() {}
void tearDown() {}

static void assert_gesture(Gesture expected, Gesture actual) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

void test_swipe_left() { assert_gesture(Gesture::SwipeLeft, classify_gesture(260, 180, 120, 185, 250)); }

void test_swipe_right() { assert_gesture(Gesture::SwipeRight, classify_gesture(100, 180, 240, 190, 250)); }

void test_swipe_up_from_bottom() {
    assert_gesture(Gesture::SwipeUpFromBottom, classify_gesture(300, 320, 300, 200, 300));
}

void test_swipe_up_from_middle_is_none() {
    assert_gesture(Gesture::None, classify_gesture(180, 200, 180, 100, 300));
}

void test_swipe_down() { assert_gesture(Gesture::SwipeDown, classify_gesture(180, 100, 185, 220, 300)); }

void test_tap() { assert_gesture(Gesture::Tap, classify_gesture(180, 180, 183, 184, 120)); }

void test_long_press() { assert_gesture(Gesture::LongPress, classify_gesture(180, 180, 180, 180, 700)); }

void test_slow_drag_is_none() { assert_gesture(Gesture::None, classify_gesture(100, 180, 200, 180, 1500)); }

void test_diagonal_is_none() { assert_gesture(Gesture::None, classify_gesture(100, 100, 170, 160, 300)); }

// Real cases from the board test: natural swipes of 600–700 ms.
void test_natural_slow_swipe_left() {
    assert_gesture(Gesture::SwipeLeft, classify_gesture(356, 187, 21, 172, 664));
}

void test_natural_slow_swipe_right() {
    assert_gesture(Gesture::SwipeRight, classify_gesture(1, 186, 332, 196, 608));
}

void test_swipe_over_800ms_is_none() { assert_gesture(Gesture::None, classify_gesture(100, 180, 300, 180, 801)); }

// Phantom touches of 10–21 ms at the bottom edge, just before an upward swipe.
void test_phantom_tap_is_none() {
    assert_gesture(Gesture::None, classify_gesture(164, 359, 164, 359, 21));
    assert_gesture(Gesture::None, classify_gesture(163, 356, 163, 356, 10));
}

void test_tap_at_min_duration() {
    assert_gesture(Gesture::Tap, classify_gesture(180, 180, 180, 180, 25));
    assert_gesture(Gesture::None, classify_gesture(180, 180, 180, 180, 24));
}

// Real quick tap measured on the board (2nd test): it was lost with the 40 ms minimum.
void test_quick_real_tap() { assert_gesture(Gesture::Tap, classify_gesture(198, 169, 198, 169, 30)); }

void test_gesture_names() {
    TEST_ASSERT_EQUAL_STRING("NONE", gesture_name(Gesture::None));
    TEST_ASSERT_EQUAL_STRING("TAP", gesture_name(Gesture::Tap));
    TEST_ASSERT_EQUAL_STRING("LONG_PRESS", gesture_name(Gesture::LongPress));
    TEST_ASSERT_EQUAL_STRING("SWIPE_LEFT", gesture_name(Gesture::SwipeLeft));
    TEST_ASSERT_EQUAL_STRING("SWIPE_RIGHT", gesture_name(Gesture::SwipeRight));
    TEST_ASSERT_EQUAL_STRING("SWIPE_UP_FROM_BOTTOM", gesture_name(Gesture::SwipeUpFromBottom));
    TEST_ASSERT_EQUAL_STRING("SWIPE_DOWN", gesture_name(Gesture::SwipeDown));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_swipe_left);
    RUN_TEST(test_swipe_right);
    RUN_TEST(test_swipe_up_from_bottom);
    RUN_TEST(test_swipe_up_from_middle_is_none);
    RUN_TEST(test_swipe_down);
    RUN_TEST(test_tap);
    RUN_TEST(test_long_press);
    RUN_TEST(test_slow_drag_is_none);
    RUN_TEST(test_diagonal_is_none);
    RUN_TEST(test_natural_slow_swipe_left);
    RUN_TEST(test_natural_slow_swipe_right);
    RUN_TEST(test_swipe_over_800ms_is_none);
    RUN_TEST(test_phantom_tap_is_none);
    RUN_TEST(test_tap_at_min_duration);
    RUN_TEST(test_quick_real_tap);
    RUN_TEST(test_gesture_names);
    return UNITY_END();
}
