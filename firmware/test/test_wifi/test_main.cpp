// Tests for the network list (lib/core/wifi_list).
#include <unity.h>

#include "wifi_list.h"

void setUp() {}
void tearDown() {}

void test_rows_order_and_marks() {
    const auto r = wifi_rows({{"Far", -80, true}, {"Near", -40, false}, {"", -30, true}, {"Home", -60, true}, {"Far", -70, true}},
                             {"Home", "Office"}, "Home");
    TEST_ASSERT_EQUAL_INT(4, r.size());
    TEST_ASSERT_EQUAL_STRING("Home", r[0].ssid.c_str());
    TEST_ASSERT_TRUE(r[0].connected && r[0].saved && r[0].secured);
    TEST_ASSERT_EQUAL_STRING("Near", r[1].ssid.c_str());
    TEST_ASSERT_FALSE(r[1].secured || r[1].saved || r[1].connected);
    TEST_ASSERT_EQUAL_STRING("Far", r[2].ssid.c_str());
    TEST_ASSERT_EQUAL_INT(-70, r[2].rssi);  // the strongest access point
    TEST_ASSERT_EQUAL_STRING("Office", r[3].ssid.c_str());
    TEST_ASSERT_EQUAL_INT(0, r[3].rssi);
    TEST_ASSERT_TRUE(r[3].saved);
}
void test_rows_empty() { TEST_ASSERT_EQUAL_INT(0, wifi_rows({}, {}, "").size()); }

void test_added_network_goes_first() {
    WifiConfig c = parse_wifi_config("[network]\nSSID=a\nPASSWORD=aaaaaaaa\nPRIORITY=7\n[network]\nSSID=b\nPRIORITY=3\n");
    TEST_ASSERT_TRUE(wifi_add(c, {"new", "p=#ss word", 0}));
    TEST_ASSERT_EQUAL_INT(3, c.networks.size());
    const WifiConfig back = parse_wifi_config(serialize_wifi_config(c, true));
    TEST_ASSERT_EQUAL_STRING("new", back.networks[0].ssid.c_str());
    TEST_ASSERT_EQUAL_STRING("p=#ss word", back.networks[0].password.c_str());
    TEST_ASSERT_EQUAL_STRING("a", back.networks[1].ssid.c_str());
}
void test_adding_a_known_network_replaces_it() {
    WifiConfig c = parse_wifi_config("[network]\nSSID=a\nPRIORITY=7\n[network]\nSSID=b\nPASSWORD=old\n");
    TEST_ASSERT_TRUE(wifi_add(c, {"b", "newpassword", 0}));
    TEST_ASSERT_EQUAL_INT(2, c.networks.size());
    TEST_ASSERT_EQUAL_STRING("b", c.networks[0].ssid.c_str());
    TEST_ASSERT_EQUAL_STRING("newpassword", c.networks[0].password.c_str());
}
void test_too_many_networks_drop_the_last() {
    WifiConfig c;
    for (int i = 0; i < 12; ++i) TEST_ASSERT_TRUE(wifi_add(c, {"n" + std::to_string(i), "", 0}));
    TEST_ASSERT_EQUAL_INT(kWifiMaxNetworks, c.networks.size());
    TEST_ASSERT_EQUAL_STRING("n11", c.networks[0].ssid.c_str());
    TEST_ASSERT_EQUAL_STRING("n2", c.networks.back().ssid.c_str());
}
void test_text_that_would_not_survive_storage_is_refused() {
    WifiConfig c;
    TEST_ASSERT_FALSE(wifi_add(c, {"", "password", 0}));
    TEST_ASSERT_FALSE(wifi_add(c, {"a", "ends with space ", 0}));
    TEST_ASSERT_FALSE(wifi_add(c, {"two\nlines", "password", 0}));
    TEST_ASSERT_EQUAL_INT(0, c.networks.size());
}
void test_remove() {
    WifiConfig c = parse_wifi_config("[network]\nSSID=a\n[network]\nSSID=b\n");
    TEST_ASSERT_TRUE(wifi_remove(c, "a"));
    TEST_ASSERT_FALSE(wifi_remove(c, "a"));
    TEST_ASSERT_EQUAL_INT(1, c.networks.size());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_rows_order_and_marks);
    RUN_TEST(test_rows_empty);
    RUN_TEST(test_added_network_goes_first);
    RUN_TEST(test_adding_a_known_network_replaces_it);
    RUN_TEST(test_too_many_networks_drop_the_last);
    RUN_TEST(test_text_that_would_not_survive_storage_is_refused);
    RUN_TEST(test_remove);
    return UNITY_END();
}
