// Tests for the on-screen keyboard (lib/core/keyboard).
#include <unity.h>

#include <set>

#include "keyboard.h"

void setUp() {}
void tearDown() {}

namespace {
int find(const Keyboard& k, char c) {
    for (int i = 0; i < Keyboard::kKeys; ++i) if (Keyboard::key(i).kind == KeyKind::Char && k.character(i) == c) return i;
    return -1;
}
int find(KeyKind kind) {
    for (int i = 0; i < Keyboard::kKeys; ++i) if (Keyboard::key(i).kind == kind) return i;
    return -1;
}
void type(Keyboard& k, const char* s) {
    for (; *s; ++s) k.press(find(k, *s));
}
}  // namespace

void test_every_key_is_inside_the_round_screen() {
    for (int i = 0; i < Keyboard::kKeys; ++i) {
        const KeyBox& b = Keyboard::key(i);
        TEST_ASSERT_TRUE(b.y >= Keyboard::kTop);
        for (int x : {b.x, b.x + b.w}) for (int y : {b.y, b.y + b.h}) {
            TEST_ASSERT_TRUE_MESSAGE((x - 180) * (x - 180) + (y - 180) * (y - 180) <= 180 * 180, "corner outside");
        }
    }
}
void test_keys_do_not_overlap_and_are_wide_enough() {
    for (int i = 0; i < Keyboard::kKeys; ++i) {
        const KeyBox& a = Keyboard::key(i);
        TEST_ASSERT_TRUE(a.w >= 31 && a.h >= 44);
        for (int j = i + 1; j < Keyboard::kKeys; ++j) {
            const KeyBox& b = Keyboard::key(j);
            TEST_ASSERT_FALSE(a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h);
        }
    }
}
void test_touch_finds_the_key() {
    for (int i = 0; i < Keyboard::kKeys; ++i) {
        const KeyBox& b = Keyboard::key(i);
        TEST_ASSERT_EQUAL_INT(i, Keyboard::key_at(b.x + b.w / 2, b.y + b.h / 2));
    }
    TEST_ASSERT_EQUAL_INT(-1, Keyboard::key_at(180, 60));
    TEST_ASSERT_EQUAL_INT(find(KeyKind::Ok), Keyboard::key_at(180, 359));
    Keyboard k;
    k.open("", 10);
    TEST_ASSERT_EQUAL_INT(find(k, 'q'), Keyboard::key_at(5, 100));  // the edge counts as the closest key
}
void test_every_printable_character_can_be_typed() {
    Keyboard k;
    k.open("", 10);
    std::set<char> seen = {' '};
    const auto collect = [&] {
        for (int i = 0; i < Keyboard::kKeys; ++i) if (Keyboard::key(i).kind == KeyKind::Char) seen.insert(k.character(i));
    };
    collect();
    k.press(find(KeyKind::Shift));
    collect();
    k.press(find(KeyKind::Page));
    collect();
    k.press(find(KeyKind::Shift));
    collect();
    TEST_ASSERT_EQUAL_INT(95, seen.size());
    for (char c : seen) TEST_ASSERT_TRUE(c >= 32 && c < 127);
}
void test_shift_lasts_one_letter_and_locks_on_the_second_press() {
    Keyboard k;
    k.open("", 20);
    const int shift = find(KeyKind::Shift);
    k.press(shift);
    type(k, "A");
    type(k, "b");
    k.press(shift);
    k.press(shift);
    TEST_ASSERT_TRUE(k.locked());
    type(k, "CD");
    k.press(shift);
    type(k, "e");
    TEST_ASSERT_EQUAL_STRING("AbCDe", k.text().c_str());
}
void test_page_key_goes_to_numbers_and_back() {
    Keyboard k;
    k.open("", 20);
    k.press(find(KeyKind::Page));
    TEST_ASSERT_FALSE(k.letters());
    type(k, "12@");
    k.press(find(KeyKind::Shift));
    type(k, "[");
    k.press(find(KeyKind::Page));
    TEST_ASSERT_TRUE(k.letters());
    TEST_ASSERT_FALSE(k.shifted());
    k.press(find(KeyKind::Space));
    type(k, "z");
    TEST_ASSERT_EQUAL_STRING("12@[ z", k.text().c_str());
}
void test_edit_in_the_middle() {
    Keyboard k;
    k.open("casa", 20);
    TEST_ASSERT_EQUAL_INT(4, k.cursor());
    k.move(-2);
    k.press(find(KeyKind::Delete));
    type(k, "o");
    TEST_ASSERT_EQUAL_STRING("cosa", k.text().c_str());
    k.move(-50);
    k.press(find(KeyKind::Delete));  // nothing to the left
    TEST_ASSERT_EQUAL_STRING("cosa", k.text().c_str());
    k.move(50);
    TEST_ASSERT_EQUAL_INT(4, k.cursor());
}
void test_maximum_length() {
    Keyboard k;
    k.open("ab", 3);
    type(k, "cd");
    TEST_ASSERT_EQUAL_STRING("abc", k.text().c_str());
}
void test_visible_part_follows_the_cursor() {
    Keyboard k;
    k.open("0123456789", 20);
    size_t col = 0;
    TEST_ASSERT_EQUAL_STRING("6789", k.visible(5, col).c_str());  // the cursor needs a column at the end
    TEST_ASSERT_EQUAL_INT(4, col);
    k.move(-10);
    TEST_ASSERT_EQUAL_STRING("01234", k.visible(5, col).c_str());
    TEST_ASSERT_EQUAL_INT(0, col);
    TEST_ASSERT_EQUAL_STRING("0123456789", k.visible(20, col).c_str());
}
void test_bad_keys_and_clear() {
    Keyboard k;
    k.open("x", 5);
    TEST_ASSERT_TRUE(k.press(-1) == KeyKind::None);
    TEST_ASSERT_TRUE(k.press(Keyboard::kKeys) == KeyKind::None);
    TEST_ASSERT_TRUE(k.press(find(KeyKind::Ok)) == KeyKind::Ok);
    k.clear();
    TEST_ASSERT_EQUAL_STRING("", k.text().c_str());
    TEST_ASSERT_EQUAL_INT(0, k.cursor());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_every_key_is_inside_the_round_screen);
    RUN_TEST(test_keys_do_not_overlap_and_are_wide_enough);
    RUN_TEST(test_touch_finds_the_key);
    RUN_TEST(test_every_printable_character_can_be_typed);
    RUN_TEST(test_shift_lasts_one_letter_and_locks_on_the_second_press);
    RUN_TEST(test_page_key_goes_to_numbers_and_back);
    RUN_TEST(test_edit_in_the_middle);
    RUN_TEST(test_maximum_length);
    RUN_TEST(test_visible_part_follows_the_cursor);
    RUN_TEST(test_bad_keys_and_clear);
    return UNITY_END();
}
