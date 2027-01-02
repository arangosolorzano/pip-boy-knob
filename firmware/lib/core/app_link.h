#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <string>
#include <vector>

#include "steps_feed.h"
#include "weather_report.h"

// Messages between the knob and our Android app. The format is in docs/android-app.md.
constexpr const char* kAppService = "50697042-6f79-4b6e-6f62-000000000001";
constexpr const char* kAppRx = "50697042-6f79-4b6e-6f62-000000000002";
constexpr const char* kAppTx = "50697042-6f79-4b6e-6f62-000000000003";
constexpr int kAppProtocol = 3;
constexpr size_t kAppMaxMessage = 4096;
constexpr size_t kAppMaxPiece = 512;

enum AppToKnob : uint8_t {
    APP_HELLO = 1, APP_TIME, APP_ALERT, APP_CALL_OVER, APP_MUSIC, APP_ROUTE, APP_WEATHER, APP_PLACE, APP_HEALTH, APP_SETTING,
    APP_ASK, APP_CHAT_KEPT
};
enum KnobToApp : uint8_t { KNOB_STATUS = 1, KNOB_KEY, KNOB_VOLUME, KNOB_RESULT, KNOB_FIND, KNOB_STATE, KNOB_STATIONS, KNOB_CHAT, KNOB_UPDATE, KNOB_WEEK };

class AppMessage {
public:
    explicit AppMessage(uint8_t type = 0, std::string body = "") : type_(type), body_(std::move(body)) {}
    uint8_t type() const { return type_; }
    AppMessage& put(uint8_t tag, const std::string& value);
    AppMessage& put(uint8_t tag, int value) { return put(tag, std::to_string(value)); }
    bool valid() const;                     // the fields fill the body exactly
    std::string text(uint8_t tag) const;    // "" if missing
    long long number(uint8_t tag, long long missing) const;  // also when it is not a number
    void reserve(size_t bytes) { body_.reserve(bytes); }  // over 4 KB it goes to PSRAM instead of internal memory
    std::vector<std::string> pieces(size_t max) const;  // max: bytes that fit in one write

    // The same pieces one by one, without a copy of the whole. send(data, size) returns false to stop; so does this.
    template <typename F>
    bool each_piece(size_t max, F send) const {
        uint8_t piece[kAppMaxPiece];
        const size_t room = (max < 2 ? 2 : max > kAppMaxPiece ? kAppMaxPiece : max) - 1;
        size_t at = 0;
        do {
            const size_t len = body_.size() - at < room ? body_.size() - at : room;
            piece[0] = type_ | (at + len < body_.size() ? 0x80 : 0);
            memcpy(piece + 1, body_.data() + at, len);
            if (!send(static_cast<const uint8_t*>(piece), len + 1)) return false;
            at += len;
        } while (at < body_.size());
        return true;
    }

private:
    uint8_t type_;
    std::string body_;
};

// Joins the pieces again.
class AppReceiver {
public:
    bool feed(const uint8_t* data, size_t len, AppMessage& out);  // true when a valid message is complete
    void reset();

private:
    uint8_t type_ = 0;
    bool dropping_ = false;  // too long: the rest of it is ignored
    std::string body_;
};

bool app_weather(const AppMessage& m, WeatherReport& out);  // false, without touching out, if there is nothing usable
std::vector<DaySteps> app_steps(const AppMessage& m);
std::string app_time_zone(int seconds_east);  // for TZ: "<+1000>-10:00"

struct HealthToday {  // -1: not known
    int day = -1, metres = -1, kcal = -1, heart = -1, sleep_min = -1;
};
HealthToday app_health(const AppMessage& m);
