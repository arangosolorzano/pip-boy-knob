// Tests for the health log: counters per day, week, totals and saving as text.
#include <unity.h>

#include "health_log.h"

void setUp() {}
void tearDown() {}

const int kDay = day_number(2026, 12, 23);  // Wednesday

void test_day_number() {
    TEST_ASSERT_EQUAL(0, day_number(1970, 1, 1));
    TEST_ASSERT_EQUAL(1, day_number(2024, 3, 1) - day_number(2024, 2, 29));
    TEST_ASSERT_EQUAL(1, day_number(2027, 1, 1) - day_number(2026, 12, 31));
    TEST_ASSERT_EQUAL(3, weekday(kDay));
    TEST_ASSERT_EQUAL(0, weekday(kDay + 4));
}
void test_add_and_correct() {
    HealthLog log;
    TEST_ASSERT_EQUAL(0, log.get(kDay, HEALTH_WATER));
    TEST_ASSERT_EQUAL(2, log.add(kDay, HEALTH_WATER, 2));
    TEST_ASSERT_EQUAL(1, log.add(kDay, HEALTH_WATER, -1));
    TEST_ASSERT_EQUAL(0, log.add(kDay, HEALTH_WATER, -5));
    TEST_ASSERT_EQUAL(99, log.add(kDay, HEALTH_BEER, 500));
    TEST_ASSERT_EQUAL(0, log.get(kDay, HEALTH_COFFEE));
}
void test_days_are_separate() {
    HealthLog log;
    log.add(kDay, HEALTH_COFFEE, 3);
    TEST_ASSERT_EQUAL(0, log.get(kDay + 1, HEALTH_COFFEE));
}
void test_week_totals() {
    HealthLog log;
    log.add(kDay, HEALTH_WATER, 4);
    log.add(kDay - 6, HEALTH_WATER, 3);
    log.add(kDay - 7, HEALTH_WATER, 9);
    TEST_ASSERT_EQUAL(7, log.week_total(kDay, HEALTH_WATER));
    TEST_ASSERT_EQUAL(9, log.week_total(kDay - 7, HEALTH_WATER));
}
void test_save_and_load() {
    HealthLog log;
    log.add(kDay, HEALTH_WATER, 5);
    log.add(kDay, HEALTH_BEER, 1);
    log.set(kDay - 1, HEALTH_STEPS, 12345);
    TEST_ASSERT_EQUAL_STRING("2026-12-22,0,0,0,12345\n2026-12-23,5,0,1,0\n", log.serialize().c_str());
    HealthLog back;
    back.parse(log.serialize());
    TEST_ASSERT_EQUAL_STRING(log.serialize().c_str(), back.serialize().c_str());
}
void test_garbage_is_ignored() {
    HealthLog log;
    log.parse("hola\n2026-12-23,5\n\n2026-13-99,1,1,1,1\n2026-12-23,2,-4,700,8\n");
    TEST_ASSERT_EQUAL(2, log.get(kDay, HEALTH_WATER));
    TEST_ASSERT_EQUAL(0, log.get(kDay, HEALTH_COFFEE));
    TEST_ASSERT_EQUAL(99, log.get(kDay, HEALTH_BEER));
}
void test_old_days_are_dropped() {
    HealthLog log;
    for (int i = 0; i < 200; ++i) log.add(kDay + i, HEALTH_WATER, 99);
    TEST_ASSERT_EQUAL(0, log.get(kDay, HEALTH_WATER));
    TEST_ASSERT_EQUAL(99, log.get(kDay + 199, HEALTH_WATER));
    TEST_ASSERT_TRUE(log.serialize().size() < 3900);  // fits in one NVS entry
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_day_number);
    RUN_TEST(test_add_and_correct);
    RUN_TEST(test_days_are_separate);
    RUN_TEST(test_week_totals);
    RUN_TEST(test_save_and_load);
    RUN_TEST(test_garbage_is_ignored);
    RUN_TEST(test_old_days_are_dropped);
    return UNITY_END();
}
