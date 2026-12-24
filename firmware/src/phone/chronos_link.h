#pragma once
#include <stdint.h>

#include <string>

#include "pc_keys.h"

// BLE link with the Chronos Android app (ChronosESP32 library over NimBLE). Texts arrive already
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

struct PhoneWeather {
    struct Day {
        int weekday, icon, temp, high, low;  // weekday: 0 = Sunday; icon: index into Txt::Conditions
    };
    int count = 0;
    Day days[7] = {};
    std::string city;
};
bool chronos_take_weather(PhoneWeather& out);

// Phone controls. They do not block: the phone task sends them.
enum class MediaKey { None, Previous, Toggle, Next };
void chronos_media(MediaKey key);
void chronos_volume(int steps);  // + up, - down

// PC mode over Bluetooth: the knob is also a media remote for a paired PC, with the phone connected or not.
bool ble_pc_connected();  // a paired PC (never the phone) is using the remote
void ble_pc_key(PcKey key);  // these do not block either
void ble_pc_volume(int steps);
