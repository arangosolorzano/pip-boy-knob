#pragma once
#include <stdint.h>

#include <string>

#include "app_link.h"
#include "pc_keys.h"
#include "weather_report.h"

// BLE link with the phone: our own Android app (docs/android-app.md) or Chronos (ChronosESP32 library over NimBLE).
// While our app is connected, what comes from Chronos is ignored. Texts arrive already
// cleaned for our fonts. The phone has to pair with the 6-digit code shown on the
// knob's screen (new every time); until then nothing from it is accepted. Its contents are never written to Serial: they are private messages.
void chronos_begin(const char* device_name);  // device_name must stay alive (literal)
void chronos_loop();  // called by its own task; no need to call it from outside
bool chronos_connected();  // connected and paired
void chronos_set_battery(int percent, bool charging);  // what the app and the PC see

struct PhoneAlert {
    std::string app, title, text;  // text already includes the title
    bool call = false;
};
struct PhoneMusic {
    std::string title, artist, app;
    bool playing = false;
};
struct PhoneNav {
    static constexpr int kIconSize = 48;
    bool active = false;
    bool has_icon = false;
    std::string title, directions, eta, distance, duration;
    uint8_t icon[kIconSize * kIconSize / 8] = {};
};

constexpr uint32_t kNoPairCode = UINT32_MAX;
// Code to show, or kNoPairCode if no longer needed.
bool chronos_take_pair_code(uint32_t& code);

// Return true, and fill in the data, if there is something new since the last call. From any task.
bool chronos_take_alert(PhoneAlert& out);
bool chronos_take_music(PhoneMusic& out);
bool chronos_take_nav(PhoneNav& out);

using PhoneWeather = WeatherReport;
bool chronos_take_weather(PhoneWeather& out);
struct PhoneHealth {
    std::vector<DaySteps> steps;
    HealthToday today;
};
bool chronos_take_health(PhoneHealth& out);  // only from our app
bool chronos_take_call_over();               // the call shown last is no longer ringing
bool phone_app_connected();                  // our app, not Chronos
void phone_app_find(bool ring);               // makes the phone ring, or stop
void phone_app_test(const uint8_t* data, size_t len);  // a piece of a message, as if it came from the app

// Phone controls. They do not block: the phone task sends them.
enum class MediaKey { None, Previous, Toggle, Next };
void chronos_media(MediaKey key);
void chronos_volume(int steps);  // + up, - down

// PC mode over Bluetooth: the knob is also a media remote for a paired PC, with the phone connected or not.
bool ble_pc_connected();  // a paired PC (never the phone) is using the remote
void ble_pc_key(PcKey key);  // these do not block either
void ble_pc_volume(int steps);
void ble_pc_set_service(bool on);  // test: turns the media remote service on or off and restarts the knob
