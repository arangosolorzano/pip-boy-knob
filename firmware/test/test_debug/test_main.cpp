// Tests for the commands that arrive over the USB cable (lib/core/command_line).
#include <unity.h>

#include <vector>

#include "command_line.h"

void setUp() {}
void tearDown() {}

static std::vector<std::string> all(const std::string& bytes) {
    CommandLine line;
    std::vector<std::string> out;
    std::string command;
    for (char c : bytes)
        if (line.feed(c, command)) out.push_back(command);
    return out;
}

void test_a_whole_line_is_a_command() {
    const auto c = all("@t\n@T180,25\r\n");
    TEST_ASSERT_EQUAL(2, c.size());
    TEST_ASSERT_EQUAL_STRING("t", c[0].c_str());
    TEST_ASSERT_EQUAL_STRING("T180,25", c[1].c_str());
}
void test_loose_letters_do_nothing() { TEST_ASSERT_EQUAL(0, all("tkz\nPASSWORD=tk@k\n\n@\n").size()); }
void test_unfinished_line_does_nothing() { TEST_ASSERT_EQUAL(0, all("@pcservice").size()); }
void test_damaged_line_is_dropped_and_the_next_one_works() {
    const auto c = all(std::string("@t\x01\n@\xC3\xA1\n@t\0\n", 12) + "@l\n");
    TEST_ASSERT_EQUAL(1, c.size());
    TEST_ASSERT_EQUAL_STRING("l", c[0].c_str());
}
void test_too_long_line_is_dropped_whole() {
    const auto c = all("@" + std::string(1000, 'A') + "\n@l\n");
    TEST_ASSERT_EQUAL(1, c.size());
    TEST_ASSERT_EQUAL_STRING("l", c[0].c_str());
}
void test_a_piece_of_an_app_message_fits() { TEST_ASSERT_EQUAL(1, all("@A" + std::string(200, '0') + "\n").size()); }

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_a_whole_line_is_a_command);
    RUN_TEST(test_loose_letters_do_nothing);
    RUN_TEST(test_unfinished_line_does_nothing);
    RUN_TEST(test_damaged_line_is_dropped_and_the_next_one_works);
    RUN_TEST(test_too_long_line_is_dropped_whole);
    RUN_TEST(test_a_piece_of_an_app_message_fits);
    return UNITY_END();
}
