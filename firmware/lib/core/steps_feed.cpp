#include "steps_feed.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config_parser.h"
#include "health_log.h"
#include "json_text.h"

namespace {

std::string percent(const std::string& s) {
    std::string out;
    for (const unsigned char c : s) {
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c && strchr("-._~", c))) {
            out += static_cast<char>(c);
            continue;
        }
        char buf[4];
        snprintf(buf, sizeof(buf), "%%%02X", c);
        out += buf;
    }
    return out;
}

std::string midnight(int day) {
    int y, m, d;
    civil_date(day, y, m, d);
    char buf[80];
    snprintf(buf, sizeof(buf), R"({"date":{"year":%d,"month":%d,"day":%d},"time":{"hours":0}})", y, m, d);
    return buf;
}

int number(const char* v, size_t n) { return n > 0 && n < 8 && *v >= '0' && *v <= '9' ? atoi(std::string(v, n).c_str()) : -1; }

}  // namespace

StepsAccount steps_account(const std::string& text) {
    auto values = parse_key_values(text);
    return {values["CLIENT_ID"], values["CLIENT_SECRET"], values["REFRESH_TOKEN"]};
}

std::string steps_token_form(const StepsAccount& a) {
    return "grant_type=refresh_token&client_id=" + percent(a.client_id) + "&client_secret=" + percent(a.client_secret) +
           "&refresh_token=" + percent(a.refresh_token);
}

bool steps_token(char* json, size_t len, StepsToken& token) {
    token = {};
    json_walk(json, len, [&](const char* path, JsonType type, char* v, size_t n) {
        if (type == JsonType::String && strcmp(path, "access_token") == 0) token.access.assign(v, n);
        if (type == JsonType::Other && strcmp(path, "expires_in") == 0) token.seconds = number(v, n);
    });
    return !token.access.empty() && token.seconds > 0;
}

std::string steps_request(int today, int days) {
    return R"({"range":{"start":)" + midnight(today - days + 1) + R"(,"end":)" + midnight(today + 1) + R"(},"windowSizeDays":1})";
}

std::vector<DaySteps> steps_parse(char* json, size_t len) {
    std::vector<DaySteps> out;
    int y = 0, m = 0, d = 0, steps = -1;
    const auto finish = [&] {
        if (steps >= 0 && y >= 2000 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= 31)
            out.push_back({day_number(y, m, d), steps});
        y = m = d = 0;
        steps = -1;
    };
    json_walk(json, len, [&](const char* path, JsonType type, char* v, size_t n) {
        if (strcmp(path, "rollupDataPoints") == 0 && type == JsonType::Object) finish();
        else if (strcmp(path, "rollupDataPoints.civilStartTime.date.year") == 0) y = number(v, n);
        else if (strcmp(path, "rollupDataPoints.civilStartTime.date.month") == 0) m = number(v, n);
        else if (strcmp(path, "rollupDataPoints.civilStartTime.date.day") == 0) d = number(v, n);
        else if (strcmp(path, "rollupDataPoints.steps.countSum") == 0) steps = number(v, n);
    });
    finish();
    return out;
}
