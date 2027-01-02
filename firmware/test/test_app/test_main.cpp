// Tests for the messages of our Android app (lib/core/app_link). The same bytes are in the app's own tests.
#include <unity.h>

#include "app_link.h"

void setUp() {}
void tearDown() {}

static bool feed(AppReceiver& r, const std::string& piece, AppMessage& out) {
    return r.feed(reinterpret_cast<const uint8_t*>(piece.data()), piece.size(), out);
}

void test_bytes_of_a_message() {
    const auto p = AppMessage(KNOB_VOLUME).put(1, -2).pieces(100);
    TEST_ASSERT_EQUAL(1, p.size());
    const uint8_t expected[] = {3, 1, 2, 0, '-', '2'};
    TEST_ASSERT_EQUAL(sizeof(expected), p[0].size());
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, p[0].data(), sizeof(expected));
}
void test_a_long_message_is_cut_and_joined() {
    const std::string text(300, 'x');
    const auto p = AppMessage(APP_ALERT).put(1, "Mail").put(3, text).pieces(20);
    TEST_ASSERT_TRUE(p.size() > 10);
    AppReceiver r;
    AppMessage m;
    for (size_t i = 0; i < p.size(); ++i) {
        TEST_ASSERT_TRUE(p[i].size() <= 20);
        TEST_ASSERT_EQUAL(i + 1 == p.size(), feed(r, p[i], m));
    }
    TEST_ASSERT_EQUAL(APP_ALERT, m.type());
    TEST_ASSERT_EQUAL_STRING("Mail", m.text(1).c_str());
    TEST_ASSERT_EQUAL_STRING("", m.text(2).c_str());
    TEST_ASSERT_EQUAL_STRING(text.c_str(), m.text(3).c_str());
}
void test_a_message_without_fields() {
    AppReceiver r;
    AppMessage m;
    TEST_ASSERT_TRUE(feed(r, AppMessage(APP_CALL_OVER).pieces(20)[0], m));
    TEST_ASSERT_EQUAL(APP_CALL_OVER, m.type());
}
void test_broken_messages_are_dropped() {
    AppReceiver r;
    AppMessage m;
    TEST_ASSERT_FALSE(feed(r, "", m));
    TEST_ASSERT_FALSE(feed(r, std::string("\x03\x01\x05\x00" "ab", 6), m));  // says 5 bytes, brings 2
    TEST_ASSERT_FALSE(feed(r, std::string("\x03\x01", 2), m));
    // One that was left halfway does not spoil the next.
    TEST_ASSERT_FALSE(feed(r, std::string("\x83\x01\x05\x00" "ab", 6), m));
    TEST_ASSERT_TRUE(feed(r, AppMessage(APP_HELLO).put(1, 1).pieces(20)[0], m));
    TEST_ASSERT_EQUAL(1, m.number(1, 0));
}
void test_too_long_is_dropped_whole() {
    AppReceiver r;
    AppMessage m;
    const auto p = AppMessage(APP_ALERT).put(3, std::string(kAppMaxMessage + 200, 'x')).pieces(200);
    for (const auto& piece : p) TEST_ASSERT_FALSE(feed(r, piece, m));
    TEST_ASSERT_TRUE(feed(r, AppMessage(APP_HELLO).put(1, 1).pieces(20)[0], m));
}
void test_numbers() {
    AppMessage m(APP_TIME);
    m.put(1, "1798500000").put(2, "-3600").put(3, "abc").put(4, "");
    TEST_ASSERT_TRUE(m.number(1, 0) == 1798500000LL);
    TEST_ASSERT_EQUAL(-3600, m.number(2, 0));
    TEST_ASSERT_EQUAL(7, m.number(3, 7));
    TEST_ASSERT_EQUAL(7, m.number(4, 7));
    TEST_ASSERT_EQUAL(7, m.number(5, 7));
}
void test_weather() {
    WeatherReport w;
    TEST_ASSERT_FALSE(app_weather(AppMessage(APP_WEATHER).put(1, "Town"), w));
    TEST_ASSERT_FALSE(app_weather(AppMessage(APP_WEATHER).put(2, "9,1,2,3,4"), w));   // no such weekday
    TEST_ASSERT_FALSE(app_weather(AppMessage(APP_WEATHER).put(2, "1,99,2,3,4"), w));  // no such icon
    TEST_ASSERT_TRUE(app_weather(AppMessage(APP_WEATHER).put(1, "Town").put(2, "1,3,21,25,-4;2,0,0,26,15;bad"), w));
    TEST_ASSERT_EQUAL(2, w.count);
    TEST_ASSERT_EQUAL_STRING("Town", w.city.c_str());
    TEST_ASSERT_EQUAL(3, w.days[0].icon);
    TEST_ASSERT_EQUAL(-4, w.days[0].low);
    TEST_ASSERT_EQUAL(26, w.days[1].high);
}
void test_steps_and_health() {
    AppMessage m(APP_HEALTH);
    m.put(1, "20815,5000;20816,13000;x,1;20817,-5").put(2, 20816).put(3, 9100).put(6, 431);
    const auto d = app_steps(m);
    TEST_ASSERT_EQUAL(2, d.size());
    TEST_ASSERT_EQUAL(20816, d[1].day);
    TEST_ASSERT_EQUAL(13000, d[1].steps);
    const HealthToday h = app_health(m);
    TEST_ASSERT_EQUAL(20816, h.day);
    TEST_ASSERT_EQUAL(9100, h.metres);
    TEST_ASSERT_EQUAL(-1, h.kcal);
    TEST_ASSERT_EQUAL(-1, h.heart);
    TEST_ASSERT_EQUAL(431, h.sleep_min);
}
void test_time_zone() {
    TEST_ASSERT_EQUAL_STRING("<+1000>-10:00", app_time_zone(36000).c_str());
    TEST_ASSERT_EQUAL_STRING("<-0330>+03:30", app_time_zone(-12600).c_str());
    TEST_ASSERT_EQUAL_STRING("<+0000>-00:00", app_time_zone(0).c_str());
}

void test_pieces_without_copies() {
    AppMessage m(KNOB_CHAT);
    m.reserve(4200);
    m.put(3, std::string(300, 'q')).put(4, "answer");
    const auto expected = m.pieces(100);
    std::vector<std::string> got;
    m.each_piece(100, [&](const uint8_t* d, size_t n) { got.emplace_back(reinterpret_cast<const char*>(d), n); return true; });
    TEST_ASSERT_TRUE(expected == got);
    int calls = 0;
    TEST_ASSERT_FALSE(m.each_piece(100, [&](const uint8_t*, size_t) { return ++calls < 2; }));  // the link broke: stop
    TEST_ASSERT_EQUAL(2, calls);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_bytes_of_a_message);
    RUN_TEST(test_a_long_message_is_cut_and_joined);
    RUN_TEST(test_a_message_without_fields);
    RUN_TEST(test_broken_messages_are_dropped);
    RUN_TEST(test_too_long_is_dropped_whole);
    RUN_TEST(test_numbers);
    RUN_TEST(test_weather);
    RUN_TEST(test_steps_and_health);
    RUN_TEST(test_time_zone);
    RUN_TEST(test_pieces_without_copies);
    return UNITY_END();
}
