// Tests for the list of phone alerts and reminders.
#include <unity.h>

#include "alert_list.h"

void setUp() {}
void tearDown() {}

void test_newest_first_and_limited() {
    AlertList l(3);
    for (const char* t : {"a", "b", "c", "d"}) l.add({"10:00", t, false});
    TEST_ASSERT_EQUAL(3, l.size());
    TEST_ASSERT_EQUAL_STRING("d", l.at(0).text.c_str());
    TEST_ASSERT_EQUAL_STRING("b", l.at(2).text.c_str());
}
void test_repeated_alert_moves_up() {  // Android repeats the notification when it is updated
    AlertList l(5);
    l.add({"10:00", "leche", true});
    l.add({"10:01", "pan", false});
    l.add({"10:05", "leche", false});
    TEST_ASSERT_EQUAL(2, l.size());
    TEST_ASSERT_EQUAL_STRING("10:05", l.at(0).time.c_str());
    TEST_ASSERT_FALSE(l.at(0).done);
}
void test_toggle_ignores_bad_index() {
    AlertList l(2);
    l.add({"10:00", "leche", false});
    l.toggle(0);
    TEST_ASSERT_TRUE(l.at(0).done);
    l.toggle(-1);
    l.toggle(7);
    TEST_ASSERT_TRUE(l.at(0).done);
}
void test_save_and_load() {
    AlertList l(5);
    l.add({"10:00", "comprar\tpan\nhoy", true});
    l.add({"", "llamar", false});
    AlertList back(5);
    back.parse(l.serialize());
    TEST_ASSERT_EQUAL(2, back.size());
    TEST_ASSERT_EQUAL_STRING("llamar", back.at(0).text.c_str());
    TEST_ASSERT_EQUAL_STRING("", back.at(0).time.c_str());
    TEST_ASSERT_EQUAL_STRING("comprar pan hoy", back.at(1).text.c_str());
    TEST_ASSERT_TRUE(back.at(1).done);
}
void test_load_garbage() {
    AlertList l(5);
    l.parse("hola\n\n1\t10:00\n0\t10:00\tok\n");
    TEST_ASSERT_EQUAL(1, l.size());
}
void test_reminder_by_name() {
    TEST_ASSERT_EQUAL_STRING("milk", reminder_text("Reminder", "", "milk").c_str());
    TEST_ASSERT_EQUAL_STRING("RECORDATORIOS: pan", reminder_text("Message", "RECORDATORIOS", "RECORDATORIOS: pan").c_str());
    TEST_ASSERT_EQUAL_STRING("", reminder_text("Instagram", "ana", "ana: hi").c_str());
    TEST_ASSERT_EQUAL_STRING("", reminder_text("", "", "").c_str());
}
// Chronos does not name the Samsung app: the title is the reminder and the body is only its time.
void test_samsung_reminder_by_its_shape() {
    for (const char* time : {"6:04pm", "6:04 pm", "18:04", "6:04 p. m.", "12:30 AM"}) {
        TEST_ASSERT_EQUAL_STRING("Pay rent", reminder_text("Message", "Pay rent", std::string("Pay rent: ") + time).c_str());
    }
}
void test_ordinary_messages_are_not_reminders() {
    for (const char* body : {"see you at 6:04 pm", "6:04 pm ok?", "604", "6:4", "99:99", "", "pm"}) {
        TEST_ASSERT_EQUAL_STRING("", reminder_text("Message", "Ana", std::string("Ana: ") + body).c_str());
    }
    TEST_ASSERT_EQUAL_STRING("", reminder_text("WhatsApp", "Ana", "Ana: 6:04 pm").c_str());  // a known app
    TEST_ASSERT_EQUAL_STRING("", reminder_text("Message", "", "6:04 pm").c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_newest_first_and_limited);
    RUN_TEST(test_repeated_alert_moves_up);
    RUN_TEST(test_toggle_ignores_bad_index);
    RUN_TEST(test_save_and_load);
    RUN_TEST(test_load_garbage);
    RUN_TEST(test_reminder_by_name);
    RUN_TEST(test_samsung_reminder_by_its_shape);
    RUN_TEST(test_ordinary_messages_are_not_reminders);
    return UNITY_END();
}
