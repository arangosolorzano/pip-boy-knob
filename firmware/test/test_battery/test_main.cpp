// Tests for the LiPo charge curve (lib/core/battery): millivolts → percentage.
#include <unity.h>

#include "battery.h"

void setUp() {}
void tearDown() {}

void test_full() { TEST_ASSERT_EQUAL_INT(100, battery_percent(4200)); }

void test_empty() { TEST_ASSERT_EQUAL_INT(0, battery_percent(3400)); }

void test_mid() { TEST_ASSERT_EQUAL_INT(55, battery_percent(3800)); }

// Halfway between 3800 (55 %) and 4000 (80 %).
void test_interpolate() { TEST_ASSERT_INT_WITHIN(1, 67, battery_percent(3900)); }

void test_clamp_high() { TEST_ASSERT_EQUAL_INT(100, battery_percent(4350)); }

void test_clamp_low() { TEST_ASSERT_EQUAL_INT(0, battery_percent(3000)); }

// Every point of the table is exact.
void test_all_knots() {
    TEST_ASSERT_EQUAL_INT(80, battery_percent(4000));
    TEST_ASSERT_EQUAL_INT(35, battery_percent(3700));
    TEST_ASSERT_EQUAL_INT(15, battery_percent(3600));
}

// No backward jumps: more voltage never gives a lower percentage.
void test_monotonic() {
    int prev = battery_percent(3000);
    for (int mv = 3001; mv <= 4400; ++mv) {
        const int p = battery_percent(mv);
        TEST_ASSERT_TRUE(p >= prev);
        prev = p;
    }
}

// With USB the board measured 4418-4444 mV; on battery only, 4140 mV (full: 4200 mV).
void test_external_power_with_usb_readings() {
    TEST_ASSERT_TRUE(battery_on_external_power(4418));
    TEST_ASSERT_TRUE(battery_on_external_power(4444));
}
void test_external_power_false_on_battery() {
    TEST_ASSERT_FALSE(battery_on_external_power(4140));
    TEST_ASSERT_FALSE(battery_on_external_power(4200));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_full);
    RUN_TEST(test_empty);
    RUN_TEST(test_mid);
    RUN_TEST(test_interpolate);
    RUN_TEST(test_clamp_high);
    RUN_TEST(test_clamp_low);
    RUN_TEST(test_all_knots);
    RUN_TEST(test_monotonic);
    RUN_TEST(test_external_power_with_usb_readings);
    RUN_TEST(test_external_power_false_on_battery);
    return UNITY_END();
}
