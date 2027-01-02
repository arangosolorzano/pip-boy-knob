// Tests for the health log: counters per day, week, totals and saving as text.
#include <unity.h>

#include <stdio.h>

#include "health_log.h"
#include "json_text.h"
#include "steps_feed.h"

void setUp() {}
void tearDown() {}

const int kDay = day_number(2026, 12, 23);  // Wednesday

void test_day_number() {
    TEST_ASSERT_EQUAL(0, day_number(1970, 1, 1));
    TEST_ASSERT_EQUAL(1, day_number(2024, 3, 1) - day_number(2024, 2, 29));
    TEST_ASSERT_EQUAL(1, day_number(2027, 1, 1) - day_number(2026, 12, 31));
    TEST_ASSERT_EQUAL(3, weekday(kDay));
    TEST_ASSERT_EQUAL(0, weekday(kDay + 4));
}
void test_add_and_correct() {
    HealthLog log;
    TEST_ASSERT_EQUAL(0, log.get(kDay, HEALTH_WATER));
    TEST_ASSERT_EQUAL(2, log.add(kDay, HEALTH_WATER, 2));
    TEST_ASSERT_EQUAL(1, log.add(kDay, HEALTH_WATER, -1));
    TEST_ASSERT_EQUAL(0, log.add(kDay, HEALTH_WATER, -5));
    TEST_ASSERT_EQUAL(99, log.add(kDay, HEALTH_BEER, 500));
    TEST_ASSERT_EQUAL(0, log.get(kDay, HEALTH_COFFEE));
}
void test_days_are_separate() {
    HealthLog log;
    log.add(kDay, HEALTH_COFFEE, 3);
    TEST_ASSERT_EQUAL(0, log.get(kDay + 1, HEALTH_COFFEE));
}
void test_week_totals() {
    HealthLog log;
    log.add(kDay, HEALTH_WATER, 4);
    log.add(kDay - 6, HEALTH_WATER, 3);
    log.add(kDay - 7, HEALTH_WATER, 9);
    TEST_ASSERT_EQUAL(7, log.week_total(kDay, HEALTH_WATER));
    TEST_ASSERT_EQUAL(9, log.week_total(kDay - 7, HEALTH_WATER));
}
void test_save_and_load() {
    HealthLog log;
    log.add(kDay, HEALTH_WATER, 5);
    log.add(kDay, HEALTH_BEER, 1);
    log.set(kDay - 1, HEALTH_STEPS, 12345);
    TEST_ASSERT_EQUAL_STRING("2026-12-22,0,0,0,12345\n2026-12-23,5,0,1,0\n", log.serialize().c_str());
    HealthLog back;
    back.parse(log.serialize());
    TEST_ASSERT_EQUAL_STRING(log.serialize().c_str(), back.serialize().c_str());
}
void test_garbage_is_ignored() {
    HealthLog log;
    log.parse("hola\n2026-12-23,5\n\n2026-13-99,1,1,1,1\n2026-12-23,2,-4,700,8\n");
    TEST_ASSERT_EQUAL(2, log.get(kDay, HEALTH_WATER));
    TEST_ASSERT_EQUAL(0, log.get(kDay, HEALTH_COFFEE));
    TEST_ASSERT_EQUAL(99, log.get(kDay, HEALTH_BEER));
}
void test_old_days_are_dropped() {
    HealthLog log;
    for (int i = 0; i < 200; ++i) log.add(kDay + i, HEALTH_WATER, 99);
    TEST_ASSERT_EQUAL(0, log.get(kDay, HEALTH_WATER));
    TEST_ASSERT_EQUAL(99, log.get(kDay + 199, HEALTH_WATER));
    TEST_ASSERT_TRUE(log.serialize().size() < 3900);  // fits in one NVS entry
}

static std::vector<DaySteps> parse(std::string s) { return steps_parse(&s[0], s.size()); }

void test_civil_date() {
    int y, m, d;
    for (const int day : {0, kDay, day_number(2028, 2, 29), day_number(2027, 1, 1)}) {
        civil_date(day, y, m, d);
        TEST_ASSERT_EQUAL(day, day_number(y, m, d));
    }
    civil_date(kDay, y, m, d);
    TEST_ASSERT_EQUAL(2026, y);
    TEST_ASSERT_EQUAL(12, m);
    TEST_ASSERT_EQUAL(23, d);
}
void test_account_needs_its_three_parts() {
    const StepsAccount a = steps_account("CLIENT_ID=id.apps\nCLIENT_SECRET=s-1\nREFRESH_TOKEN=1//0g=\n");
    TEST_ASSERT_TRUE(a.valid());
    TEST_ASSERT_EQUAL_STRING("id.apps", a.client_id.c_str());
    TEST_ASSERT_EQUAL_STRING("s-1", a.client_secret.c_str());
    TEST_ASSERT_EQUAL_STRING("1//0g=", a.refresh_token.c_str());
    TEST_ASSERT_FALSE(steps_account("CLIENT_ID=id\nCLIENT_SECRET=s\n").valid());
    TEST_ASSERT_FALSE(steps_account("").valid());
}
void test_token_form_encodes_every_value() {
    TEST_ASSERT_EQUAL_STRING("grant_type=refresh_token&client_id=a.b&client_secret=c%2Bd&refresh_token=1%2F%2F0g%3D",
                             steps_token_form({"a.b", "c+d", "1//0g="}).c_str());
}
void test_access_token() {
    StepsToken t;
    std::string s = R"({"access_token": "ya29.x", "expires_in": 3599, "scope": "x", "token_type": "Bearer"})";
    TEST_ASSERT_TRUE(steps_token(&s[0], s.size(), t));
    TEST_ASSERT_EQUAL_STRING("ya29.x", t.access.c_str());
    TEST_ASSERT_EQUAL(3599, t.seconds);
    s = R"({"error": "invalid_grant", "error_description": "Token has been expired or revoked."})";
    TEST_ASSERT_FALSE(steps_token(&s[0], s.size(), t));
}
void test_request_covers_whole_days() {
    TEST_ASSERT_EQUAL_STRING(
        R"({"range":{"start":{"date":{"year":2026,"month":12,"day":20},"time":{"hours":0}},"end":{"date":{"year":2027,"month":1,"day":3},"time":{"hours":0}}},"windowSizeDays":1})",
        steps_request(day_number(2027, 1, 2), 14).c_str());  // the end is not included
}
void test_week_for_the_phone() {
    HealthLog log;
    log.set(20000, HEALTH_WATER, 3);
    log.set(20000, HEALTH_STEPS, 6205);
    log.set(19994, HEALTH_BEER, 1);
    log.set(19993, HEALTH_BEER, 9);  // the week before
    TEST_ASSERT_EQUAL_STRING(
        "19994,0,0,1,0;19995,0,0,0,0;19996,0,0,0,0;19997,0,0,0,0;19998,0,0,0,0;19999,0,0,0,0;20000,3,0,0,6205",
        log.week_text(20000).c_str());
}

void test_daily_steps() {
    const auto d = parse(R"({"rollupDataPoints":[
        {"civilStartTime":{"date":{"year":2026,"month":12,"day":23},"time":{}},"civilEndTime":{"date":{"year":2026,"month":12,"day":24},"time":{}},"steps":{"countSum":"3822"}},
        {"civilStartTime":{"date":{"year":2026,"month":12,"day":22},"time":{}},"civilEndTime":{"date":{"year":2026,"month":12,"day":23},"time":{}}},
        {"steps":{"countSum":"15"},"civilStartTime":{"date":{"year":2026,"month":12,"day":21},"time":{}}}]})");
    TEST_ASSERT_EQUAL(2, d.size());  // the day without a figure is left as it was
    TEST_ASSERT_EQUAL(kDay, d[0].day);
    TEST_ASSERT_EQUAL(3822, d[0].steps);
    TEST_ASSERT_EQUAL(kDay - 2, d[1].day);
    TEST_ASSERT_EQUAL(15, d[1].steps);
}
void test_strange_answers_give_no_steps() {
    TEST_ASSERT_EQUAL(0, parse("{}").size());
    TEST_ASSERT_EQUAL(0, parse("<html>").size());
    TEST_ASSERT_EQUAL(0, parse(R"({"rollupDataPoints":[{"civilStartTime":{"date":{"year":2026,"month":13,"day":40}},"steps":{"countSum":"5"}},
        {"steps":{"countSum":"6"}},{"civilStartTime":{"date":{"year":2026,"month":12,"day":23}},"steps":{"countSum":"x"}}]})").size());
}
void test_a_number_cut_short_is_not_taken() {
    std::string s = R"({"a":70)";
    TEST_ASSERT_FALSE(json_walk(&s[0], s.size(), [](const char*, JsonType, char*, size_t) { TEST_FAIL(); }));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_day_number);
    RUN_TEST(test_add_and_correct);
    RUN_TEST(test_days_are_separate);
    RUN_TEST(test_week_totals);
    RUN_TEST(test_save_and_load);
    RUN_TEST(test_garbage_is_ignored);
    RUN_TEST(test_old_days_are_dropped);
    RUN_TEST(test_civil_date);
    RUN_TEST(test_account_needs_its_three_parts);
    RUN_TEST(test_token_form_encodes_every_value);
    RUN_TEST(test_access_token);
    RUN_TEST(test_request_covers_whole_days);
    RUN_TEST(test_week_for_the_phone);
    RUN_TEST(test_daily_steps);
    RUN_TEST(test_strange_answers_give_no_steps);
    RUN_TEST(test_a_number_cut_short_is_not_taken);
    return UNITY_END();
}
