#include "app_link.h"

#include <stdio.h>
#include <stdlib.h>

#include <algorithm>

namespace {

constexpr uint8_t kMore = 0x80;
constexpr size_t kFieldHead = 3;
constexpr int kIcons = 9;  // in Txt::Conditions

// Calls field(tag, value) for each one. False if they do not fill the body exactly.
template <typename F>
bool each_field(const std::string& body, F field) {
    size_t i = 0;
    while (i < body.size()) {
        if (body.size() - i < kFieldHead) return false;
        const auto byte = [&](size_t k) { return static_cast<uint8_t>(body[i + k]); };
        const size_t len = byte(1) | byte(2) << 8;
        if (body.size() - i - kFieldHead < len) return false;
        field(byte(0), i + kFieldHead, len);
        i += kFieldHead + len;
    }
    return true;
}

// "1,2;3,4" → the groups with exactly `count` whole numbers.
std::vector<std::vector<int>> groups(const std::string& s, size_t count) {
    std::vector<std::vector<int>> out;
    const char* p = s.c_str();
    while (*p) {
        std::vector<int> numbers;
        bool ok = true;
        for (;;) {
            char* end;
            numbers.push_back(static_cast<int>(strtol(p, &end, 10)));
            ok = ok && end != p && (*end == ',' || *end == ';' || !*end);
            p = end;
            while (*p && *p != ',' && *p != ';') ++p;
            if (*p != ',') break;
            ++p;
        }
        if (*p == ';') ++p;
        if (ok && numbers.size() == count) out.push_back(numbers);
    }
    return out;
}

}  // namespace

AppMessage& AppMessage::put(uint8_t tag, const std::string& value) {
    const size_t len = std::min(value.size(), kAppMaxMessage * 2);
    body_ += static_cast<char>(tag);
    body_ += static_cast<char>(len & 0xFF);
    body_ += static_cast<char>(len >> 8);
    body_.append(value, 0, len);
    return *this;
}

bool AppMessage::valid() const {
    return each_field(body_, [](uint8_t, size_t, size_t) {});
}

std::string AppMessage::text(uint8_t tag) const {
    std::string out;
    each_field(body_, [&](uint8_t t, size_t at, size_t len) {
        if (t == tag) out = body_.substr(at, len);
    });
    return out;
}

long long AppMessage::number(uint8_t tag, long long missing) const {
    const std::string s = text(tag);
    char* end;
    const long long n = strtoll(s.c_str(), &end, 10);
    return s.empty() || *end ? missing : n;
}

std::vector<std::string> AppMessage::pieces(size_t max) const {
    const size_t room = max > 1 ? max - 1 : 1;
    std::vector<std::string> out;
    size_t at = 0;
    do {
        const size_t len = std::min(room, body_.size() - at);
        const bool more = at + len < body_.size();
        out.push_back(static_cast<char>(type_ | (more ? kMore : 0)) + body_.substr(at, len));
        at += len;
    } while (at < body_.size());
    return out;
}

void AppReceiver::reset() {
    type_ = 0;
    dropping_ = false;
    body_.clear();
}

bool AppReceiver::feed(const uint8_t* data, size_t len, AppMessage& out) {
    if (len == 0) return false;
    const uint8_t type = data[0] & ~kMore;
    if (type != type_) reset();
    type_ = type;
    if (body_.size() + len - 1 > kAppMaxMessage) dropping_ = true;
    if (dropping_) body_.clear();
    else body_.append(reinterpret_cast<const char*>(data + 1), len - 1);
    if (data[0] & kMore) return false;
    const bool complete = !dropping_;
    const AppMessage m(type, std::move(body_));
    reset();
    if (!complete || !m.valid()) return false;
    out = m;
    return true;
}

bool app_weather(const AppMessage& m, WeatherReport& out) {
    WeatherReport w;
    for (const auto& n : groups(m.text(2), 5)) {
        if (n[0] < 0 || n[0] > 6 || n[1] < 0 || n[1] >= kIcons || w.count == 7) continue;
        w.days[w.count++] = {n[0], n[1], n[2], n[3], n[4]};
    }
    if (w.count == 0) return false;
    w.city = m.text(1);
    out = w;
    return true;
}

std::vector<DaySteps> app_steps(const AppMessage& m) {
    std::vector<DaySteps> out;
    for (const auto& n : groups(m.text(1), 2)) {
        if (n[0] > 0 && n[1] >= 0) out.push_back({n[0], n[1]});
    }
    return out;
}

std::string app_time_zone(int seconds_east) {
    const int m = abs(seconds_east) / 60;
    char s[32];
    snprintf(s, sizeof(s), "<%c%02d%02d>%c%02d:%02d", seconds_east < 0 ? '-' : '+', m / 60 % 100, m % 60,
             seconds_east < 0 ? '+' : '-', m / 60 % 100, m % 60);
    return s;
}

HealthToday app_health(const AppMessage& m) {
    const auto n = [&](uint8_t tag) { return static_cast<int>(m.number(tag, -1)); };
    return {n(2), n(3), n(4), n(5), n(6)};
}
