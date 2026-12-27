// Tests for the interface language: English by default, Spanish selectable.
#include <string.h>
#include <unity.h>

#include "i18n.h"

void setUp() { set_language(Lang::En); }
void tearDown() {}

// Goes first and without calling set_language(): the program's initial value.
Lang g_initial = language();
void test_english_is_the_default() { TEST_ASSERT_TRUE(g_initial == Lang::En); }

void test_switching_changes_the_text() {
    TEST_ASSERT_EQUAL_STRING("SETTINGS", tr(Txt::Settings));
    set_language(Lang::Es);
    TEST_ASSERT_EQUAL_STRING("AJUSTES", tr(Txt::Settings));
    set_language(Lang::En);
    TEST_ASSERT_EQUAL_STRING("SETTINGS", tr(Txt::Settings));
}

void test_parse_language() {
    TEST_ASSERT_TRUE(parse_language("es") == Lang::Es);
    TEST_ASSERT_TRUE(parse_language("ES") == Lang::Es);
    TEST_ASSERT_TRUE(parse_language("en") == Lang::En);
    TEST_ASSERT_TRUE(parse_language("") == Lang::En);
    TEST_ASSERT_TRUE(parse_language("fr") == Lang::En);
}

// The fonts only have ASCII and Latin-1 (0x20-0x7E, 0xA0-0xFF): in UTF-8, prefix C2 or C3.
void test_every_text_exists_and_fits_the_fonts() {
    for (int l = 0; l < static_cast<int>(Lang::Count); ++l) {
        set_language(static_cast<Lang>(l));
        for (int i = 0; i < static_cast<int>(Txt::Count); ++i) {
            const char* s = tr(static_cast<Txt>(i));
            TEST_ASSERT_NOT_NULL(s);
            TEST_ASSERT_TRUE_MESSAGE(s[0] != 0, "empty text");
            for (const char* p = s; *p; ++p) {
                const unsigned char c = static_cast<unsigned char>(*p);
                const bool ok = (c >= 0x20 && c < 0x7F) || (c & 0xC0) == 0x80 || c == 0xC2 || c == 0xC3;
                TEST_ASSERT_TRUE_MESSAGE(ok, s);
            }
        }
    }
}

// The question must say which link found the PC: both looked the same and hid a loose cable.
void test_pc_question_names_the_link() {
    TEST_ASSERT_EQUAL_STRING("VIA USB CABLE", tr(Txt::ViaUsb));
    TEST_ASSERT_EQUAL_STRING("VIA BLUETOOTH", tr(Txt::ViaBluetooth));
    set_language(Lang::Es);
    TEST_ASSERT_EQUAL_STRING("POR CABLE USB", tr(Txt::ViaUsb));
    TEST_ASSERT_EQUAL_STRING("POR BLUETOOTH", tr(Txt::ViaBluetooth));
}

// What is erased must be said before erasing it.
void test_reset_says_what_it_erases_and_keeps() {
    const char* en = tr(Txt::ResetBody);
    for (const char* word : {"Wi-Fi", "AI key", "pairings", "settings", "SD", "HEALTH"}) TEST_ASSERT_NOT_NULL_MESSAGE(strstr(en, word), word);
    set_language(Lang::Es);
    const char* es = tr(Txt::ResetBody);
    for (const char* word : {"Wi-Fi", "emparejamientos", "ajustes", "SD", "SALUD"}) TEST_ASSERT_NOT_NULL_MESSAGE(strstr(es, word), word);
}

void test_lists_have_the_same_length() {
    const struct { Txt id; int n; } lists[] = {{Txt::Weekdays, 7}, {Txt::WeekLetters, 7}, {Txt::Months, 12}, {Txt::Conditions, 9}};
    for (const auto& l : lists) {
        for (int k = 0; k < static_cast<int>(Lang::Count); ++k) {
            set_language(static_cast<Lang>(k));
            TEST_ASSERT_TRUE(!tr_item(l.id, l.n - 1).empty());
            TEST_ASSERT_TRUE(tr_item(l.id, l.n).empty());
        }
    }
}
void test_list_items() {
    TEST_ASSERT_EQUAL_STRING("SUN", tr_item(Txt::Weekdays, 0).c_str());
    TEST_ASSERT_EQUAL_STRING("DEC", tr_item(Txt::Months, 11).c_str());
    TEST_ASSERT_EQUAL_STRING("PARTLY CLOUDY", tr_item(Txt::Conditions, 0).c_str());
    TEST_ASSERT_EQUAL_STRING("", tr_item(Txt::Conditions, -1).c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_english_is_the_default);
    RUN_TEST(test_switching_changes_the_text);
    RUN_TEST(test_parse_language);
    RUN_TEST(test_every_text_exists_and_fits_the_fonts);
    RUN_TEST(test_pc_question_names_the_link);
    RUN_TEST(test_reset_says_what_it_erases_and_keeps);
    RUN_TEST(test_lists_have_the_same_length);
    RUN_TEST(test_list_items);
    return UNITY_END();
}
