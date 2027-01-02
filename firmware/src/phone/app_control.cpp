#include "app_control.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include <atomic>
#include <deque>
#include <mutex>

#include "chronos_link.h"
#include "fw_update.h"
#include "hal/audio.h"
#include "hal/haptics.h"
#include "hal/storage.h"
#include "net/ai_talk.h"
#include "net/radio_player.h"
#include "net/update_client.h"
#include "net/wifi_manager.h"
#include "quiet_hours.h"
#include "ui/health_view.h"
#include "ui/shell.h"

namespace {

struct Request {
    std::string name;
    int value;
};
std::mutex g_mutex;  // protects the four below
std::string g_week;
std::atomic<uint32_t> g_week_changes{0};
std::deque<Request> g_requests;
UiPrefs g_prefs;
QuietHours g_quiet;
std::atomic<uint32_t> g_changes{0};
size_t g_program = 0;  // size of this firmware

// For the UI task, with the numbers it accepts.
constexpr struct {
    const char* name;
    int min, max;
} kForScreen[] = {{"brightness", 5, 100}, {"crt", 0, 128}, {"theme", 0, 1}, {"lights", 0, 3}, {"language", 0, 1},
                  {"water", -20, 20}, {"coffee", -20, 20}, {"beer", -20, 20},  // added to the ones of today
                  {"play", -1, kMaxStations - 1}, {"find", 0, 1}, {"restart", 1, 1}};

bool save_quiet(const QuietHours& q) {
    Preferences p;
    if (!p.begin("quiet", false)) return false;
    const std::string text = quiet_text(q);
    const bool ok = p.putString("hours", text.c_str()) == text.size();
    p.end();
    std::lock_guard<std::mutex> lock(g_mutex);
    g_quiet = q;
    return ok;
}

void apply(const Request& r) {
    UiPrefs u = shell_prefs();
    if (r.name == "brightness") u.brightness = r.value;
    else if (r.name == "crt") u.crt = r.value;
    else if (r.name == "theme") u.theme = r.value ? Theme::Amber : Theme::Green;
    else if (r.name == "lights") u.lights = static_cast<LedMode>(r.value);
    else if (r.name == "language") u.lang = static_cast<Lang>(r.value);
    else if (r.name == "water") return health_view_add(HEALTH_WATER, r.value);
    else if (r.name == "coffee") return health_view_add(HEALTH_COFFEE, r.value);
    else if (r.name == "beer") return health_view_add(HEALTH_BEER, r.value);
    else if (r.name == "play") return r.value < 0 ? radio_stop() : radio_play(r.value);
    else if (r.name == "find") {
        if (!r.value) {
            shell_hide_toast();
            return audio_find_stop();
        }
        radio_stop();
        ai_talk_stop();
        haptics_alert();
        return audio_find();
    } else if (r.name == "restart") {
        shell_toast(tr(Txt::Restarting), "", 3000);
        lv_refr_now(nullptr);
        delay(300);
        ESP.restart();
    }
    shell_set_prefs(u);
}

// The screen says what is going on even if the phone goes away.
void show_update() {
    static UpdatePhase last = UpdatePhase::Idle;
    static int percent = -1;
    const UpdatePhase p = update_phase();
    const bool working = p == UpdatePhase::Downloading || p == UpdatePhase::Installing;
    if (p == last && (!working || update_percent() == percent)) return;
    if (p != last || update_percent() / 5 != percent / 5) ++g_changes;
    const bool was_working = last == UpdatePhase::Downloading || last == UpdatePhase::Installing;
    last = p;
    percent = update_percent();
    char body[48];
    snprintf(body, sizeof(body), "%s %d%%", tr(p == UpdatePhase::Installing ? Txt::UpdateWriting : Txt::UpdateGetting), percent);
    if (working) shell_toast(tr(Txt::Updating), body, 30000);
    if (p == UpdatePhase::Restarting) shell_toast(tr(Txt::Restarting), update_version().c_str(), 10000);
    if (p == UpdatePhase::Failed && was_working) shell_toast(tr(Txt::Failure), tr(Txt::UpdateFailed), 5000);
}

void on_timer(lv_timer_t*) {
    for (;;) {
        std::unique_lock<std::mutex> lock(g_mutex);
        if (g_requests.empty()) break;
        const Request r = g_requests.front();
        g_requests.pop_front();
        lock.unlock();
        apply(r);
        ++g_changes;
    }
    const UiPrefs now = shell_prefs();
    std::unique_lock<std::mutex> lock(g_mutex);
    const bool same = now.theme == g_prefs.theme && now.brightness == g_prefs.brightness && now.crt == g_prefs.crt &&
                      now.lights == g_prefs.lights && now.lang == g_prefs.lang;
    g_prefs = now;
    lock.unlock();
    if (!same) ++g_changes;
    static uint32_t seen = 0;
    if (seen != health_view_changes()) {
        seen = health_view_changes();
        std::string week = health_view_week();
        lock.lock();
        if (week != g_week) {
            g_week = std::move(week);
            ++g_week_changes;
        }
        lock.unlock();
    }
    show_update();
}

}  // namespace

void app_control_begin() {
    Preferences p;
    if (p.begin("quiet", true)) {
        parse_quiet(p.getString("hours", "").c_str(), g_quiet);
        p.end();
    }
    g_program = ESP.getSketchSize();
    g_prefs = shell_prefs();
    lv_timer_create(on_timer, 100, nullptr);
}

bool app_control_setting(const std::string& name, const std::string& value, bool& ok) {
    ok = false;
    if (name == "quiet") {
        QuietHours q;
        ok = parse_quiet(value, q) && save_quiet(q);
    } else if (name == "stations") {
        ok = radio_set_stations(value);
    } else if (name == "update") {
        ok = value == "check" || value == "install";
        if (value == "check") update_check();
        if (value == "install") update_install();
    } else {
        for (const auto& s : kForScreen) {
            if (name != s.name) continue;
            char* end;
            const long n = strtol(value.c_str(), &end, 10);
            ok = !value.empty() && !*end && n >= s.min && n <= s.max;
            if (!ok) return true;
            std::lock_guard<std::mutex> lock(g_mutex);
            g_requests.push_back({name, static_cast<int>(n)});
            return true;
        }
        return false;
    }
    ++g_changes;
    return true;
}

AppMessage app_control_state() {
    std::unique_lock<std::mutex> lock(g_mutex);
    const UiPrefs u = g_prefs;
    const std::string quiet = quiet_text(g_quiet);
    lock.unlock();
    int used = 0, total = 0;
    storage_usage_mb(used, total);
    AppMessage m(KNOB_STATE);
    m.put(1, kFirmwareVersion)
        .put(2, static_cast<int>(millis() / 1000))
        .put(3, static_cast<int>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024))
        .put(4, static_cast<int>(heap_caps_get_total_size(MALLOC_CAP_INTERNAL) / 1024))
        .put(5, static_cast<int>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024))
        .put(6, static_cast<int>(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024))
        .put(7, static_cast<int>(g_program / 1024))
        .put(8, static_cast<int>(kMaxFirmware / 1024))
        .put(9, used)
        .put(10, total)
        .put(11, wifi_current())
        .put(12, wifi_rssi())
        .put(13, ble_pc_connected())
        .put(14, u.brightness)
        .put(15, u.crt)
        .put(16, u.theme == Theme::Amber)
        .put(17, static_cast<int>(u.lights))
        .put(18, static_cast<int>(u.lang))
        .put(19, quiet);
    return m;
}

AppMessage app_control_stations() {
    return AppMessage(KNOB_STATIONS).put(1, stations_text(radio_stations())).put(2, radio_station());
}

AppMessage app_control_update() {
    return AppMessage(KNOB_UPDATE).put(1, static_cast<int>(update_phase())).put(2, update_percent()).put(3, update_version());
}

AppMessage app_control_week() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return AppMessage(KNOB_WEEK).put(1, g_week);
}

uint32_t app_control_week_changes() { return g_week_changes; }

uint32_t app_control_changes() { return g_changes; }

bool quiet_hours_now() {
    struct tm now;
    const bool known = local_now(now);
    std::lock_guard<std::mutex> lock(g_mutex);
    return quiet_now(g_quiet, known ? now.tm_hour * 60 + now.tm_min : -1);
}
