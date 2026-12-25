// Tests for the history of phone alerts.
#include <unity.h>

#include "alert_list.h"

void setUp() {}
void tearDown() {}

void test_newest_first_and_limited() {
    AlertList l(3);
    for (const char* t : {"a", "b", "c", "d"}) l.add({"10:00", t});
    TEST_ASSERT_EQUAL(3, l.size());
    TEST_ASSERT_EQUAL_STRING("d", l.at(0).text.c_str());
    TEST_ASSERT_EQUAL_STRING("b", l.at(2).text.c_str());
}
void test_repeated_alert_moves_up() {  // Android repeats the notification when it is updated
    AlertList l(5);
    l.add({"10:00", "leche"});
    l.add({"10:01", "pan"});
    l.add({"10:05", "leche"});
    TEST_ASSERT_EQUAL(2, l.size());
    TEST_ASSERT_EQUAL_STRING("10:05", l.at(0).time.c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_newest_first_and_limited);
    RUN_TEST(test_repeated_alert_moves_up);
    return UNITY_END();
}
