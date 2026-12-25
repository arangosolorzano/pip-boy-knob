// Tests for the computer figures sent by pc/pipboy_pc.py (lib/core/pc_stats).
#include <unity.h>

#include <cstring>

#include "pc_stats.h"

void setUp() {}
void tearDown() {}

static bool parse(const char* s, PcStats& out) { return parse_pc_stats(s, strlen(s), out); }

void test_reads_every_figure() {
    PcStats p;
    TEST_ASSERT_TRUE(parse("PIPPC1 cpu=23 cput=54 ram=9830 ramt=16325 gpu=7 gput=51 vram=2100 vramt=8192 down=1250 up=80", p));
    TEST_ASSERT_EQUAL(23, p.cpu);
    TEST_ASSERT_EQUAL(54, p.cpu_temp);
    TEST_ASSERT_EQUAL(9830, p.ram_mb);
    TEST_ASSERT_EQUAL(16325, p.ram_total_mb);
    TEST_ASSERT_EQUAL(7, p.gpu);
    TEST_ASSERT_EQUAL(51, p.gpu_temp);
    TEST_ASSERT_EQUAL(2100, p.vram_mb);
    TEST_ASSERT_EQUAL(8192, p.vram_total_mb);
    TEST_ASSERT_EQUAL(1250, p.down_kb);
    TEST_ASSERT_EQUAL(80, p.up_kb);
}
void test_missing_figures_are_unknown_and_not_kept_from_before() {
    PcStats p;
    parse("PIPPC1 cpu=23 gpu=50", p);
    TEST_ASSERT_TRUE(parse("PIPPC1 cpu=24 new=5\n", p));
    TEST_ASSERT_EQUAL(24, p.cpu);
    TEST_ASSERT_EQUAL(-1, p.gpu);
}
void test_impossible_figures_are_unknown() {
    PcStats p;
    TEST_ASSERT_TRUE(parse("PIPPC1 cpu=101 gpu=-4 gput=abc ram=12x down=99999999999999 up=5", p));
    TEST_ASSERT_EQUAL(-1, p.cpu);
    TEST_ASSERT_EQUAL(-1, p.gpu);
    TEST_ASSERT_EQUAL(-1, p.gpu_temp);
    TEST_ASSERT_EQUAL(-1, p.ram_mb);
    TEST_ASSERT_EQUAL(-1, p.down_kb);
    TEST_ASSERT_EQUAL(5, p.up_kb);
}
void test_other_packets_leave_the_figures_alone() {
    PcStats p;
    p.cpu = 9;
    TEST_ASSERT_FALSE(parse("", p));
    TEST_ASSERT_FALSE(parse("PIPPC1", p));
    TEST_ASSERT_FALSE(parse("PIPPC12 cpu=5", p));
    TEST_ASSERT_FALSE(parse("hello cpu=5", p));
    TEST_ASSERT_FALSE(parse("PIPPC1 other=5", p));
    TEST_ASSERT_EQUAL(9, p.cpu);
}
void test_length_is_respected() {
    PcStats p;
    TEST_ASSERT_TRUE(parse_pc_stats("PIPPC1 cpu=23", 12, p));  // the packet ends at "cpu=2"
    TEST_ASSERT_EQUAL(2, p.cpu);
}
void test_texts() {
    TEST_ASSERT_EQUAL_STRING("23%", pc_load_text(23, -1).c_str());
    TEST_ASSERT_EQUAL_STRING("23%  54°", pc_load_text(23, 54).c_str());
    TEST_ASSERT_EQUAL_STRING("--", pc_load_text(-1, -1).c_str());
    TEST_ASSERT_EQUAL_STRING("9.6/16 GB", pc_memory_text(9830, 16325).c_str());
    TEST_ASSERT_EQUAL_STRING("--", pc_memory_text(100, -1).c_str());
    TEST_ASSERT_EQUAL_STRING("80 K", pc_rate_text(80).c_str());
    TEST_ASSERT_EQUAL_STRING("1.0 M", pc_rate_text(1000).c_str());
    TEST_ASSERT_EQUAL_STRING("12.5 M", pc_rate_text(12540).c_str());
    TEST_ASSERT_EQUAL_STRING("125 M", pc_rate_text(125400).c_str());
    TEST_ASSERT_EQUAL_STRING("--", pc_rate_text(-1).c_str());
}
void test_memory_percent() {
    TEST_ASSERT_EQUAL(50, pc_percent(8, 16));
    TEST_ASSERT_EQUAL(100, pc_percent(20, 16));
    TEST_ASSERT_EQUAL(0, pc_percent(-1, 16));
    TEST_ASSERT_EQUAL(0, pc_percent(5, 0));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_reads_every_figure);
    RUN_TEST(test_missing_figures_are_unknown_and_not_kept_from_before);
    RUN_TEST(test_impossible_figures_are_unknown);
    RUN_TEST(test_other_packets_leave_the_figures_alone);
    RUN_TEST(test_length_is_respected);
    RUN_TEST(test_texts);
    RUN_TEST(test_memory_percent);
    return UNITY_END();
}
