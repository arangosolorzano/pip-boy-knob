// Tests for what the Android app controls on the knob: quiet hours, stations, chats waiting for the phone and updates.
#include <unity.h>

#include <string>
#include <vector>

#include "chat_queue.h"
#include "fw_update.h"
#include "quiet_hours.h"
#include "radio_list.h"

void setUp() {}
void tearDown() {}

void test_quiet_hours_over_midnight() {
    const QuietHours q = {true, 22 * 60, 7 * 60};
    TEST_ASSERT_TRUE(quiet_now(q, 23 * 60));
    TEST_ASSERT_TRUE(quiet_now(q, 0));
    TEST_ASSERT_TRUE(quiet_now(q, 22 * 60));
    TEST_ASSERT_FALSE(quiet_now(q, 7 * 60));
    TEST_ASSERT_FALSE(quiet_now(q, 12 * 60));
}
void test_quiet_hours_within_a_day() {
    const QuietHours q = {true, 13 * 60, 15 * 60};
    TEST_ASSERT_TRUE(quiet_now(q, 14 * 60));
    TEST_ASSERT_FALSE(quiet_now(q, 15 * 60));
    TEST_ASSERT_FALSE(quiet_now(q, 2 * 60));
}
void test_quiet_hours_off_or_without_time() {
    TEST_ASSERT_FALSE(quiet_now({false, 0, 1439}, 600));
    TEST_ASSERT_FALSE(quiet_now({true, 0, 1439}, -1));  // the knob does not know the time yet
    TEST_ASSERT_TRUE(quiet_now({true, 480, 480}, 600));  // same hour: all day
}
void test_quiet_hours_as_text() {
    QuietHours q;
    TEST_ASSERT_TRUE(parse_quiet("1,1320,420", q));
    TEST_ASSERT_TRUE(q.on);
    TEST_ASSERT_EQUAL(1320, q.from);
    TEST_ASSERT_EQUAL(420, q.to);
    TEST_ASSERT_EQUAL_STRING("1,1320,420", quiet_text(q).c_str());
    for (const char* bad : {"", "1", "1,2", "1,1440,0", "1,-1,0", "2,0,0", "1,0,0,5", "a,b,c"}) TEST_ASSERT_FALSE(parse_quiet(bad, q));
    TEST_ASSERT_EQUAL(1320, q.from);  // untouched
}

void test_stations_come_and_go_as_text() {
    const auto s = parse_stations("JAZZ\tSWISS\thttp://a.ch/mp3\nNEWS\t\thttp://b.com:80/x\n");
    TEST_ASSERT_EQUAL(2, s.size());
    TEST_ASSERT_EQUAL_STRING("JAZZ", s[0].name.c_str());
    TEST_ASSERT_EQUAL_STRING("SWISS", s[0].detail.c_str());
    TEST_ASSERT_EQUAL_STRING("http://b.com:80/x", s[1].url.c_str());
    TEST_ASSERT_EQUAL_STRING("JAZZ\tSWISS\thttp://a.ch/mp3\nNEWS\t\thttp://b.com:80/x\n", stations_text(s).c_str());
}
void test_stations_that_cannot_play_are_left_out() {
    TEST_ASSERT_EQUAL(0, parse_stations("A\tB\thttps://a.com/x\n").size());  // there is no memory for TLS
    TEST_ASSERT_EQUAL(0, parse_stations("A\tB\n").size());
    TEST_ASSERT_EQUAL(0, parse_stations("\tB\thttp://a.com/x\n").size());
    TEST_ASSERT_EQUAL(0, parse_stations("A\tB\thttp://\n").size());
    TEST_ASSERT_EQUAL(0, parse_stations("A\tB\thttp://a.com/x y\n").size());
    TEST_ASSERT_EQUAL(0, parse_stations("A\tB\thttp://a.com/" + std::string(300, 'x') + "\n").size());
    std::string many;
    for (int i = 0; i < 20; ++i) many += "A\t\thttp://a.com/x\n";
    TEST_ASSERT_EQUAL(kMaxStations, parse_stations(many).size());
}
void test_station_names_fit_the_screen_and_the_fonts() {
    const auto s = parse_stations("A very long name of a station 📻\tand its long detail\thttp://a.com/x\n");
    TEST_ASSERT_EQUAL(1, s.size());
    TEST_ASSERT_LESS_OR_EQUAL(14, s[0].name.size());
    TEST_ASSERT_LESS_OR_EQUAL(8, s[0].detail.size());
}
void test_the_first_stations() {
    const auto s = default_stations();
    TEST_ASSERT_EQUAL(3, s.size());
    TEST_ASSERT_EQUAL(3, parse_stations(stations_text(s)).size());
    TEST_ASSERT_EQUAL_STRING(stations_text(s).c_str(), stations_text(parse_stations(stations_text(s))).c_str());
}

void test_versions_in_order() {
    TEST_ASSERT_TRUE(newer_version("0.3", "0.2"));
    TEST_ASSERT_TRUE(newer_version("0.10", "0.9"));
    TEST_ASSERT_TRUE(newer_version("0.2.1", "0.2"));
    TEST_ASSERT_TRUE(newer_version("1.0", "0.99"));
    TEST_ASSERT_FALSE(newer_version("0.2", "0.2"));
    TEST_ASSERT_FALSE(newer_version("0.2.0", "0.2"));
    TEST_ASSERT_FALSE(newer_version("0.1", "0.2"));
    for (const char* bad : {"", "x", "1.", ".1", "1..2", "1.2-beta"}) TEST_ASSERT_FALSE(newer_version(bad, "0.1"));
}
static const std::string kSha(64, 'a');
void test_the_card_of_an_update() {
    FwUpdate u;
    TEST_ASSERT_TRUE(parse_update("VERSION=0.3\nSIZE=2200000\nSHA256=" + kSha + "\nSIGNATURE=3044ff\n", u));
    TEST_ASSERT_EQUAL_STRING("0.3", u.version.c_str());
    TEST_ASSERT_EQUAL(2200000, u.size);
    TEST_ASSERT_EQUAL(32, u.sha256.size());
    TEST_ASSERT_EQUAL_HEX8(0xAA, u.sha256[0]);
    TEST_ASSERT_EQUAL(3, u.signature.size());
    TEST_ASSERT_EQUAL_HEX8(0x44, u.signature[1]);
    // What is signed: nobody can change the version or the size on the way.
    TEST_ASSERT_EQUAL_STRING(("pip-boy-knob 0.3 2200000 " + kSha).c_str(), u.signed_text().c_str());
}
void test_broken_cards_are_refused() {
    FwUpdate u;
    const std::string good = "VERSION=0.3\nSIZE=100000\nSHA256=" + kSha + "\n";
    TEST_ASSERT_FALSE(parse_update("", u));
    TEST_ASSERT_FALSE(parse_update("<html>Not found</html>", u));
    TEST_ASSERT_FALSE(parse_update(good, u));
    TEST_ASSERT_FALSE(parse_update(good + "SIGNATURE=30f\n", u));
    TEST_ASSERT_FALSE(parse_update(good + "SIGNATURE=zz\n", u));
    TEST_ASSERT_FALSE(parse_update("VERSION=0.3\nSIZE=9000000\nSHA256=" + kSha + "\nSIGNATURE=30\n", u));  // does not fit
    TEST_ASSERT_FALSE(parse_update("VERSION=0.3\nSIZE=0\nSHA256=" + kSha + "\nSIGNATURE=30\n", u));
    TEST_ASSERT_FALSE(parse_update("VERSION=0.3\nSIZE=100000\nSHA256=aa\nSIGNATURE=30\n", u));
}

void test_chats_wait_for_the_phone_in_order() {
    std::vector<ChatQueue::Chat> memory(3);
    ChatQueue q(memory.data(), 3);
    TEST_ASSERT_NULL(q.front());
    q.add(100, "one?", "yes");
    q.add(200, "two?", "no");
    TEST_ASSERT_EQUAL_STRING("one?", q.front()->question);
    TEST_ASSERT_EQUAL(100, q.front()->time);
    const uint32_t first = q.front()->id;
    TEST_ASSERT_NOT_EQUAL(0, first);
    q.kept(first + 50);  // not the one in front: nothing happens
    TEST_ASSERT_EQUAL(first, q.front()->id);
    q.kept(first);
    TEST_ASSERT_EQUAL_STRING("two?", q.front()->question);
    TEST_ASSERT_NOT_EQUAL(first, q.front()->id);
    q.kept(q.front()->id);
    TEST_ASSERT_NULL(q.front());
}
void test_without_a_phone_the_oldest_chat_goes() {
    std::vector<ChatQueue::Chat> memory(3);
    ChatQueue q(memory.data(), 3);
    for (const char* s : {"1", "2", "3", "4"}) q.add(0, s, s);
    TEST_ASSERT_EQUAL_STRING("2", q.front()->question);
    q.add(0, "", "");  // nothing was said
    TEST_ASSERT_EQUAL_STRING("2", q.front()->question);
}
void test_long_chats_are_cut_between_letters() {
    std::vector<ChatQueue::Chat> memory(1);
    ChatQueue q(memory.data(), 1);
    std::string s;
    for (int i = 0; i < 3000; ++i) s += "ñ";
    q.add(0, "x" + s, s);
    const std::string question = q.front()->question, answer = q.front()->answer;
    TEST_ASSERT_LESS_THAN(ChatQueue::kQuestion, question.size());
    TEST_ASSERT_EQUAL(1, question.size() % 2);
    TEST_ASSERT_EQUAL(0, answer.size() % 2);
    TEST_ASSERT_GREATER_THAN(ChatQueue::kAnswer - 4, answer.size());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_quiet_hours_over_midnight);
    RUN_TEST(test_quiet_hours_within_a_day);
    RUN_TEST(test_quiet_hours_off_or_without_time);
    RUN_TEST(test_quiet_hours_as_text);
    RUN_TEST(test_stations_come_and_go_as_text);
    RUN_TEST(test_stations_that_cannot_play_are_left_out);
    RUN_TEST(test_station_names_fit_the_screen_and_the_fonts);
    RUN_TEST(test_the_first_stations);
    RUN_TEST(test_versions_in_order);
    RUN_TEST(test_the_card_of_an_update);
    RUN_TEST(test_broken_cards_are_refused);
    RUN_TEST(test_chats_wait_for_the_phone_in_order);
    RUN_TEST(test_without_a_phone_the_oldest_chat_goes);
    RUN_TEST(test_long_chats_are_cut_between_letters);
    return UNITY_END();
}
