// Tests for the text configuration (lib/core/config_parser) and the status text (lib/core/status_line).
#include <unity.h>

#include "config_parser.h"
#include "status_line.h"

void setUp() {}
void tearDown() {}

#define EQ_STR(expected, actual) TEST_ASSERT_EQUAL_STRING(expected, (actual).c_str())

void test_parse_two_networks_sorted() {
    WifiConfig c = parse_wifi_config("[network]\nSSID=Movil\nPASSWORD=m\nPRIORITY=5\n\n[network]\nSSID=Casa\nPASSWORD=c\nPRIORITY=10\n");
    TEST_ASSERT_EQUAL_INT(2, c.networks.size());
    EQ_STR("Casa", c.networks[0].ssid);
    EQ_STR("Movil", c.networks[1].ssid);
    EQ_STR("m", c.networks[1].password);
}
void test_parse_bom_crlf_spaces() {
    WifiConfig c = parse_wifi_config("\xEF\xBB\xBF# x\r\n[network]\r\nSSID = Casa \r\nPASSWORD= abc \r\nPRIORITY=3\r\n");
    TEST_ASSERT_EQUAL_INT(1, c.networks.size());
    EQ_STR("Casa", c.networks[0].ssid);
    EQ_STR("abc", c.networks[0].password);
    TEST_ASSERT_EQUAL_INT(3, c.networks[0].priority);
}
void test_parse_bom_before_section() {
    TEST_ASSERT_EQUAL_INT(1, parse_wifi_config("\xEF\xBB\xBF[network]\nSSID=a\n").networks.size());
}
void test_parse_open_network() {
    WifiConfig c = parse_wifi_config("[network]\nSSID=Bar\n");
    TEST_ASSERT_EQUAL_INT(1, c.networks.size());
    EQ_STR("", c.networks[0].password);
}
void test_parse_missing_ssid_skipped() {
    WifiConfig c = parse_wifi_config("[network]\nSSID=\nPASSWORD=\nPRIORITY=10\n[network]\nPASSWORD=x\n[network]\nSSID=ok\n");
    TEST_ASSERT_EQUAL_INT(1, c.networks.size());
    EQ_STR("ok", c.networks[0].ssid);
}
void test_parse_default_priority_zero_keeps_order() {
    WifiConfig c = parse_wifi_config("[network]\nSSID=a\n[network]\nSSID=b\n");
    TEST_ASSERT_EQUAL_INT(0, c.networks[0].priority);
    EQ_STR("a", c.networks[0].ssid);
}
void test_parse_delete_flag() {
    TEST_ASSERT_TRUE(parse_wifi_config("DELETE_AFTER_IMPORT=1\n").delete_after_import);
    TEST_ASSERT_FALSE(parse_wifi_config("DELETE_AFTER_IMPORT=0\n").delete_after_import);
    TEST_ASSERT_FALSE(parse_wifi_config("").delete_after_import);
}
void test_parse_garbage_returns_empty() {
    std::string junk;
    for (int i = 0; i < 2048; ++i) junk += static_cast<char>((i * 151 + 7) & 0xFF);
    TEST_ASSERT_EQUAL_INT(0, parse_wifi_config(junk).networks.size());
    TEST_ASSERT_EQUAL_INT(0, parse_wifi_config(std::string("\0\0=\0", 4)).networks.size());
}
void test_password_with_equals_and_hash() {
    EQ_STR("a=b#c", parse_wifi_config("[network]\nSSID=s\nPASSWORD=a=b#c\n").networks[0].password);
    EQ_STR("a #b", parse_wifi_config("[network]\nSSID=s\nPASSWORD=a #b\n").networks[0].password);
}
void test_serialize_round_trip() {
    WifiConfig a = parse_wifi_config("[network]\nSSID=Señal\nPASSWORD=a=b#c\nPRIORITY=7\n[network]\nSSID=x\n");
    WifiConfig b = parse_wifi_config(serialize_wifi_config(a, true));
    TEST_ASSERT_EQUAL_INT(2, b.networks.size());
    EQ_STR("Señal", b.networks[0].ssid);
    EQ_STR("a=b#c", b.networks[0].password);
    TEST_ASSERT_EQUAL_INT(7, b.networks[0].priority);
}
void test_serialize_without_passwords() {
    const std::string t = serialize_wifi_config(parse_wifi_config("[network]\nSSID=s\nPASSWORD=secreto\n"), false);
    TEST_ASSERT_TRUE(t.find("SSID=s") != std::string::npos);
    TEST_ASSERT_TRUE(t.find("secreto") == std::string::npos);
}
void test_kv_ignores_comments_and_sections() {
    auto kv = parse_key_values("# c\n[ui]\ntheme = amber   # green | amber\nBRIGHTNESS=70\r\nLAT=\nURL=         # ej. http\nroto\n");
    TEST_ASSERT_EQUAL_INT(4, kv.size());
    EQ_STR("amber", kv["THEME"]);
    EQ_STR("70", kv["BRIGHTNESS"]);
    EQ_STR("", kv["LAT"]);
    EQ_STR("", kv["URL"]);
}
void test_kv_keeps_hash_inside_value() { EQ_STR("ab#c", parse_key_values("K=ab#c\n")["K"]); }

void test_bluetooth_summary() {
    EQ_STR("NO", bluetooth_summary(false, false));
    EQ_STR("PHONE", bluetooth_summary(true, false));
    EQ_STR("PC", bluetooth_summary(false, true));
    EQ_STR("PHONE+PC", bluetooth_summary(true, true));
}

void test_status_left_icons() {
    EQ_STR(ICON_USB "  ·  " ICON_BT, status_left(true, 94, true));
    EQ_STR(ICON_USB_OFF " 94%  ·  " ICON_BT_OFF, status_left(false, 94, false));
}
void test_status_wifi_bars() {
    EQ_STR(ICON_WIFI_4 "  ·  14:05", status_right(true, true, -50, "14:05"));
    EQ_STR(ICON_WIFI_3, status_right(true, true, -60, ""));
    EQ_STR(ICON_WIFI_2, status_right(true, true, -70, ""));
    EQ_STR(ICON_WIFI_1, status_right(true, true, -85, ""));
}
void test_status_problems() {
    EQ_STR(ICON_WIFI_OFF "  ·  14:05", status_right(true, false, 0, "14:05"));
    EQ_STR("NO SD  ·  " ICON_WIFI_4, status_right(false, true, -40, ""));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_parse_two_networks_sorted);
    RUN_TEST(test_parse_bom_crlf_spaces);
    RUN_TEST(test_parse_bom_before_section);
    RUN_TEST(test_parse_open_network);
    RUN_TEST(test_parse_missing_ssid_skipped);
    RUN_TEST(test_parse_default_priority_zero_keeps_order);
    RUN_TEST(test_parse_delete_flag);
    RUN_TEST(test_parse_garbage_returns_empty);
    RUN_TEST(test_password_with_equals_and_hash);
    RUN_TEST(test_serialize_round_trip);
    RUN_TEST(test_serialize_without_passwords);
    RUN_TEST(test_kv_ignores_comments_and_sections);
    RUN_TEST(test_kv_keeps_hash_inside_value);
    RUN_TEST(test_status_left_icons);
    RUN_TEST(test_bluetooth_summary);
    RUN_TEST(test_status_wifi_bars);
    RUN_TEST(test_status_problems);
    return UNITY_END();
}
