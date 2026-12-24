// Tests for the weather request and answer (lib/core/weather_report).
#include <unity.h>

#include "weather_report.h"

void setUp() {}
void tearDown() {}

static const char* kAnswer =
    "latitude,longitude,elevation,utc_offset_seconds,timezone,timezone_abbreviation\n"
    "40.0,-3.0,29.0,36000,Europe/Madrid,GMT+1\n\n"
    "time,temperature_2m (°C),weather_code (wmo code),is_day ()\n"
    "2026-12-24T12:00,21.4,1,1\n\n"
    "time,weather_code (wmo code),temperature_2m_max (°C),temperature_2m_min (°C)\n"
    "2026-12-24,80,32.2,20.8\n"
    "2026-12-25,3,26.8,-0.6\n";

void test_place_needs_both_coordinates() {
    WeatherPlace p;
    TEST_ASSERT_FALSE(parse_weather_place("", "", "X", p));
    TEST_ASSERT_FALSE(parse_weather_place("40.1", "", "X", p));
    TEST_ASSERT_FALSE(parse_weather_place("40.1", "abc", "X", p));
    TEST_ASSERT_FALSE(parse_weather_place("95", "10", "X", p));
    TEST_ASSERT_TRUE(parse_weather_place("40.1234567", "-3.9876543", "Town", p));
    TEST_ASSERT_EQUAL_STRING("Town", p.city.c_str());
}
void test_url_only_carries_about_1_km() {
    WeatherPlace p;
    parse_weather_place("40.1234567", "-3.9876543", "Town", p);
    const std::string url = weather_url(p);
    TEST_ASSERT_TRUE(url.find("latitude=40.12&longitude=-3.99&") != std::string::npos);
    TEST_ASSERT_TRUE(url.find("Town") == std::string::npos);
}
void test_reads_the_answer() {
    WeatherReport w;
    TEST_ASSERT_TRUE(parse_weather(kAnswer, w));
    TEST_ASSERT_EQUAL(2, w.count);
    TEST_ASSERT_EQUAL(4, w.days[0].weekday);  // Thursday
    TEST_ASSERT_EQUAL(5, w.days[1].weekday);
    TEST_ASSERT_EQUAL(21, w.days[0].temp);
    TEST_ASSERT_EQUAL(1, w.days[0].icon);  // today shows the sky right now
    TEST_ASSERT_EQUAL(32, w.days[0].high);
    TEST_ASSERT_EQUAL(4, w.days[1].icon);
    TEST_ASSERT_EQUAL(27, w.days[1].high);
    TEST_ASSERT_EQUAL(-1, w.days[1].low);
}
void test_clear_night_is_not_sunny() {
    std::string s = kAnswer;
    s.replace(s.find("21.4,1,1"), 8, "21.4,1,0");
    WeatherReport w;
    TEST_ASSERT_TRUE(parse_weather(s, w));
    TEST_ASSERT_EQUAL(8, w.days[0].icon);
}
void test_crlf_is_accepted() {
    std::string s;
    for (const char* c = kAnswer; *c; ++c) s += *c == '\n' ? std::string("\r\n") : std::string(1, *c);
    WeatherReport w;
    TEST_ASSERT_TRUE(parse_weather(s, w));
    TEST_ASSERT_EQUAL(2, w.count);
}
void test_bad_answers_leave_the_report_alone() {
    WeatherReport w;
    w.count = 3;
    TEST_ASSERT_FALSE(parse_weather("", w));
    TEST_ASSERT_FALSE(parse_weather("{\"error\":true}", w));
    TEST_ASSERT_FALSE(parse_weather(std::string(kAnswer).substr(0, 220), w));
    TEST_ASSERT_EQUAL(3, w.count);
}
void test_icons() {
    const int codes[][2] = {{0, 1}, {2, 0}, {3, 4}, {45, 7}, {51, 3}, {65, 3}, {75, 2}, {82, 3}, {86, 2}, {95, 5}, {99, 5}};
    for (const auto& c : codes) TEST_ASSERT_EQUAL(c[1], weather_icon(c[0]));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_place_needs_both_coordinates);
    RUN_TEST(test_url_only_carries_about_1_km);
    RUN_TEST(test_reads_the_answer);
    RUN_TEST(test_clear_night_is_not_sunny);
    RUN_TEST(test_crlf_is_accepted);
    RUN_TEST(test_bad_answers_leave_the_report_alone);
    RUN_TEST(test_icons);
    return UNITY_END();
}
