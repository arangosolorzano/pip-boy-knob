// Tests for when to ask "mobile mode or PC mode" on connecting a USB cable with data.
#include <unity.h>

#include "usb_prompt.h"

void setUp() {}
void tearDown() {}

void test_asks_once_when_stable() {
    UsbPrompt p;
    TEST_ASSERT_FALSE(p.update(true, 1000));
    TEST_ASSERT_FALSE(p.update(true, 2000));
    TEST_ASSERT_TRUE(p.update(true, 2600));
    TEST_ASSERT_FALSE(p.update(true, 9000));
}
void test_charger_never_asks() {
    UsbPrompt p;
    for (uint32_t t = 0; t < 60000; t += 500) TEST_ASSERT_FALSE(p.update(false, t));
}
void test_brief_contact_does_not_ask() {
    UsbPrompt p;
    p.update(true, 1000);
    p.update(false, 1500);
    TEST_ASSERT_FALSE(p.update(true, 2600));
    TEST_ASSERT_TRUE(p.update(true, 4200));
}
void test_asks_again_after_unplugging() {
    UsbPrompt p;
    p.update(true, 0);
    TEST_ASSERT_TRUE(p.update(true, 1500));
    p.update(false, 5000);
    p.update(true, 5500);  // a short dropout does not count as a disconnection
    TEST_ASSERT_FALSE(p.update(true, 7500));
    p.update(false, 10000);
    p.update(false, 12500);
    p.update(true, 13000);
    TEST_ASSERT_TRUE(p.update(true, 14500));
}
void test_skip_first() {  // leaving PC mode does not ask again
    UsbPrompt p(true);
    p.update(true, 0);
    TEST_ASSERT_FALSE(p.update(true, 5000));
}

void test_longer_wait() {  // Bluetooth: time to find out whether it is the phone
    UsbPrompt p(false, 5000);
    p.update(true, 0);
    TEST_ASSERT_FALSE(p.update(true, 4900));
    TEST_ASSERT_TRUE(p.update(true, 5000));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_asks_once_when_stable);
    RUN_TEST(test_charger_never_asks);
    RUN_TEST(test_brief_contact_does_not_ask);
    RUN_TEST(test_asks_again_after_unplugging);
    RUN_TEST(test_skip_first);
    RUN_TEST(test_longer_wait);
    return UNITY_END();
}
