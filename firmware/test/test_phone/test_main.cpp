// Tests for what comes from the phone: text cleaned for the Latin-1 font, and navigation icon.
#include <unity.h>

#include <string.h>

#include "phone_text.h"

void setUp() {}
void tearDown() {}

#define CLEAN(expected, in, max) TEST_ASSERT_EQUAL_STRING(expected, clean_text(in, max).c_str())

void test_keeps_spanish() { CLEAN("¿Qué tal, señor?", "¿Qué tal, señor?", 50); }
void test_drops_emoji_and_joins_spaces() { CLEAN("Hola tío", "Hola 😀👍 tío ❤️", 50); CLEAN("6:04 pm", "6:04\xE2\x80\xAFpm", 50); }
void test_maps_typographic_marks() { CLEAN("\"a\" 'b' - c... EUR", "“a” ‘b’ – c… €", 50); }
void test_newlines_become_spaces() { CLEAN("a b c", "a\r\nb\n\n c", 50); }
void test_cuts_by_characters() {
    CLEAN("6:04 pm", "6:04\u202Fpm", 40);  // how Android writes a time
    CLEAN("ñññ..", "ñññññññ", 5);
    CLEAN("ñññññ", "ñññññ", 5);
}
void test_broken_utf8_is_skipped() {
    CLEAN("ab", std::string("a\xC3") + "b", 50);
    CLEAN("a", "a\xE2\x80", 50);
    CLEAN("ab", "a\xFF\x80" "b", 50);
    CLEAN("", "", 50);
}
void test_only_emoji_is_empty() { CLEAN("", "😀😀", 50); }

void test_icon_expands_msb_first_with_scale() {
    uint8_t src[2] = {0x80, 0x01};  // 8x2: first pixel on the top row, last pixel on the bottom row
    uint8_t dst[16 * 4];
    memset(dst, 7, sizeof(dst));
    expand_icon(src, 8, 2, 2, dst);
    TEST_ASSERT_EQUAL_INT(255, dst[0]);
    TEST_ASSERT_EQUAL_INT(255, dst[16 + 1]);
    TEST_ASSERT_EQUAL_INT(0, dst[2]);
    TEST_ASSERT_EQUAL_INT(0, dst[2 * 16]);
    TEST_ASSERT_EQUAL_INT(255, dst[3 * 16 + 15]);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_keeps_spanish);
    RUN_TEST(test_drops_emoji_and_joins_spaces);
    RUN_TEST(test_maps_typographic_marks);
    RUN_TEST(test_newlines_become_spaces);
    RUN_TEST(test_cuts_by_characters);
    RUN_TEST(test_broken_utf8_is_skipped);
    RUN_TEST(test_only_emoji_is_empty);
    RUN_TEST(test_icon_expands_msb_first_with_scale);
    return UNITY_END();
}
