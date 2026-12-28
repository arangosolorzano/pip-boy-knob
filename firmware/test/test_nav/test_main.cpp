// Tests for the shell navigation (lib/core/shell_nav): tabs, subtabs, panel and knob mode.
#include <unity.h>

#include "shell_nav.h"

void setUp() {}
void tearDown() {}

namespace {
constexpr int kMidX = 180, kMidY = 180, kTopY = 25, kBottomY = 340;

ShellNav make_nav() {  // 5 tabs; tab 0 with 3 subtabs, tab 1 with 2
    ShellNav n(5);
    for (int i = 0; i < 3; ++i) n.add_subtab(0);
    for (int i = 0; i < 2; ++i) n.add_subtab(1);
    return n;
}
NavEvent swipe(ShellNav& n, Gesture g) { return n.on_gesture(g, kMidX, kMidY, false); }
NavEvent tap_top(ShellNav& n) { return n.on_gesture(Gesture::Tap, kMidX, kTopY, false); }
NavEvent open_panel(ShellNav& n) { return n.on_gesture(Gesture::SwipeUpFromBottom, kMidX, kBottomY, false); }
}  // namespace

void test_add_subtab_returns_index() {
    ShellNav n(5);
    TEST_ASSERT_EQUAL_INT(0, n.add_subtab(2));
    TEST_ASSERT_EQUAL_INT(1, n.add_subtab(2));
    TEST_ASSERT_EQUAL_INT(-1, n.add_subtab(5));
    TEST_ASSERT_EQUAL_INT(-1, n.add_subtab(-1));
}
void test_swipe_left_goes_next_and_wraps() {
    ShellNav n = make_nav();
    TEST_ASSERT_TRUE(swipe(n, Gesture::SwipeLeft) == NavEvent::TabChanged);
    TEST_ASSERT_EQUAL_INT(1, n.tab());
    for (int i = 0; i < 4; ++i) swipe(n, Gesture::SwipeLeft);
    TEST_ASSERT_EQUAL_INT(0, n.tab());
}
void test_swipe_right_wraps_to_last() {
    ShellNav n = make_nav();
    swipe(n, Gesture::SwipeRight);
    TEST_ASSERT_EQUAL_INT(4, n.tab());
}
void test_tap_top_toggles_knob_mode() {
    ShellNav n = make_nav();
    TEST_ASSERT_TRUE(tap_top(n) == NavEvent::ModeChanged);
    TEST_ASSERT_TRUE(n.mode() == KnobMode::SubTab);
    tap_top(n);
    TEST_ASSERT_TRUE(n.mode() == KnobMode::List);
}
void test_tap_center_does_not_change_mode() {
    ShellNav n = make_nav();
    TEST_ASSERT_TRUE(n.on_gesture(Gesture::Tap, kMidX, kMidY, false) == NavEvent::None);
    TEST_ASSERT_TRUE(n.mode() == KnobMode::List);
}
void test_knob_changes_subtab_only_in_subtab_mode() {
    ShellNav n = make_nav();
    TEST_ASSERT_TRUE(n.on_knob(1) == NavEvent::None);
    TEST_ASSERT_EQUAL_INT(0, n.subtab());
    tap_top(n);
    TEST_ASSERT_TRUE(n.on_knob(1) == NavEvent::SubTabChanged);
    TEST_ASSERT_EQUAL_INT(1, n.subtab());
}
void test_knob_subtab_clamps_at_ends() {
    ShellNav n = make_nav();
    tap_top(n);
    n.on_knob(10);
    TEST_ASSERT_EQUAL_INT(2, n.subtab());
    TEST_ASSERT_TRUE(n.on_knob(1) == NavEvent::None);
    n.on_knob(-10);
    TEST_ASSERT_EQUAL_INT(0, n.subtab());
}
void test_knob_on_tab_without_subtabs() {
    ShellNav n(5);
    tap_top(n);
    TEST_ASSERT_TRUE(n.on_knob(1) == NavEvent::None);
    TEST_ASSERT_EQUAL_INT(0, n.subtab());
}
void test_each_tab_remembers_its_subtab_and_mode_resets() {
    ShellNav n = make_nav();
    tap_top(n);
    n.on_knob(2);
    swipe(n, Gesture::SwipeLeft);
    TEST_ASSERT_EQUAL_INT(0, n.subtab());
    TEST_ASSERT_TRUE(n.mode() == KnobMode::List);
    swipe(n, Gesture::SwipeRight);
    TEST_ASSERT_EQUAL_INT(2, n.subtab());
}
void test_panel_opens_and_long_press_closes() {
    ShellNav n = make_nav();
    TEST_ASSERT_TRUE(open_panel(n) == NavEvent::PanelOpened);
    TEST_ASSERT_TRUE(n.mode() == KnobMode::Panel);
    TEST_ASSERT_TRUE(open_panel(n) == NavEvent::None);
    TEST_ASSERT_TRUE(n.on_gesture(Gesture::LongPress, kMidX, kMidY, false) == NavEvent::PanelClosed);
    TEST_ASSERT_TRUE(n.mode() == KnobMode::List);
}
void test_swipe_down_closes_panel() {
    ShellNav n = make_nav();
    open_panel(n);
    TEST_ASSERT_TRUE(swipe(n, Gesture::SwipeDown) == NavEvent::PanelClosed);
}
void test_panel_blocks_tab_change_and_top_tap() {
    ShellNav n = make_nav();
    open_panel(n);
    TEST_ASSERT_TRUE(swipe(n, Gesture::SwipeLeft) == NavEvent::None);
    TEST_ASSERT_TRUE(tap_top(n) == NavEvent::None);
    TEST_ASSERT_EQUAL_INT(0, n.tab());
    TEST_ASSERT_TRUE(n.mode() == KnobMode::Panel);
}
void test_gesture_starting_on_control_is_ignored() {
    ShellNav n = make_nav();
    TEST_ASSERT_TRUE(n.on_gesture(Gesture::SwipeLeft, kMidX, kMidY, true) == NavEvent::None);
    open_panel(n);
    TEST_ASSERT_TRUE(n.on_gesture(Gesture::LongPress, kMidX, kMidY, true) == NavEvent::None);
    TEST_ASSERT_TRUE(n.panel_open());
}
void test_long_press_goes_back_step_by_step() {
    ShellNav n = make_nav();
    tap_top(n);
    n.on_knob(1);
    TEST_ASSERT_TRUE(n.on_gesture(Gesture::LongPress, kMidX, kMidY, false) == NavEvent::ModeChanged);
    TEST_ASSERT_EQUAL_INT(1, n.subtab());
    TEST_ASSERT_TRUE(n.on_gesture(Gesture::LongPress, kMidX, kMidY, false) == NavEvent::SubTabChanged);
    TEST_ASSERT_EQUAL_INT(0, n.subtab());
    TEST_ASSERT_TRUE(n.on_gesture(Gesture::LongPress, kMidX, kMidY, false) == NavEvent::None);
}
void test_step_value_steps_and_clamps() {
    TEST_ASSERT_EQUAL_INT(60, step_value(50, 2, 5, 5, 100));
    TEST_ASSERT_EQUAL_INT(100, step_value(98, 3, 5, 5, 100));
    TEST_ASSERT_EQUAL_INT(5, step_value(10, -4, 5, 5, 100));
}

void test_go_to_opens_the_first_subtab() {
    ShellNav n = make_nav();
    swipe(n, Gesture::SwipeLeft);
    tap_top(n);
    n.on_knob(1);
    TEST_ASSERT_EQUAL_INT(1, n.subtab());
    TEST_ASSERT_TRUE(n.go_to(1) == NavEvent::TabChanged);
    TEST_ASSERT_EQUAL_INT(1, n.tab());
    TEST_ASSERT_EQUAL_INT(0, n.subtab());
    TEST_ASSERT_TRUE(n.mode() == KnobMode::List);
    n.go_to(3);
    TEST_ASSERT_EQUAL_INT(3, n.tab());
    n.go_to(1, 1);
    TEST_ASSERT_EQUAL(1, n.subtab());
    n.go_to(1, 9);  // the last one it has
    TEST_ASSERT_EQUAL(1, n.subtab());
    n.go_to(3);
    TEST_ASSERT_TRUE(n.go_to(5) == NavEvent::None);
    TEST_ASSERT_TRUE(n.go_to(-1) == NavEvent::None);
    TEST_ASSERT_EQUAL_INT(3, n.tab());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_add_subtab_returns_index);
    RUN_TEST(test_swipe_left_goes_next_and_wraps);
    RUN_TEST(test_swipe_right_wraps_to_last);
    RUN_TEST(test_tap_top_toggles_knob_mode);
    RUN_TEST(test_tap_center_does_not_change_mode);
    RUN_TEST(test_knob_changes_subtab_only_in_subtab_mode);
    RUN_TEST(test_knob_subtab_clamps_at_ends);
    RUN_TEST(test_knob_on_tab_without_subtabs);
    RUN_TEST(test_each_tab_remembers_its_subtab_and_mode_resets);
    RUN_TEST(test_panel_opens_and_long_press_closes);
    RUN_TEST(test_swipe_down_closes_panel);
    RUN_TEST(test_panel_blocks_tab_change_and_top_tap);
    RUN_TEST(test_gesture_starting_on_control_is_ignored);
    RUN_TEST(test_long_press_goes_back_step_by_step);
    RUN_TEST(test_step_value_steps_and_clamps);
    RUN_TEST(test_go_to_opens_the_first_subtab);
    return UNITY_END();
}
