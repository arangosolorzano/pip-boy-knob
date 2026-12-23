#include <unity.h>
#include <stdint.h>
#include "crt.h"

void setUp() {}
void tearDown() {}

static void fill(uint16_t* px, int n, uint16_t v) { for (int i = 0; i < n; ++i) px[i] = v; }

void test_even_rows_untouched() {
    uint16_t px[4 * 4];
    fill(px, 16, 0xFFFF);
    crt_scanlines(px, 4, 4, 0, 64);
    for (int x = 0; x < 4; ++x) {
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[0 * 4 + x]);
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[2 * 4 + x]);
    }
}

void test_odd_rows_darkened() {
    uint16_t px[4 * 4];
    fill(px, 16, 0xFFFF);
    crt_scanlines(px, 4, 4, 0, 64);
    for (int x = 0; x < 4; ++x) {
        TEST_ASSERT_EQUAL_HEX16(0xBDF7, px[1 * 4 + x]);
        TEST_ASSERT_EQUAL_HEX16(0xBDF7, px[3 * 4 + x]);
    }
}

void test_y0_offset_parity() {
    uint16_t px[2 * 2];
    fill(px, 4, 0xFFFF);
    crt_scanlines(px, 2, 2, 1, 64);
    TEST_ASSERT_EQUAL_HEX16(0xBDF7, px[0]);
    TEST_ASSERT_EQUAL_HEX16(0xBDF7, px[1]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[2]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[3]);
}

void test_strength_zero_noop() {
    uint16_t px[3 * 3];
    for (int i = 0; i < 9; ++i) px[i] = (uint16_t)(0x1234 + i * 0x0101);
    uint16_t orig[9];
    for (int i = 0; i < 9; ++i) orig[i] = px[i];
    crt_scanlines(px, 3, 3, 0, 0);
    TEST_ASSERT_EQUAL_HEX16_ARRAY(orig, px, 9);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_even_rows_untouched);
    RUN_TEST(test_odd_rows_darkened);
    RUN_TEST(test_y0_offset_parity);
    RUN_TEST(test_strength_zero_noop);
    return UNITY_END();
}
