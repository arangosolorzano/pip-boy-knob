// Pip-Boy Knob — main firmware (ESP32-S3): starts the hardware, the shell and the periodic status.
#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>

#include "battery.h"
#include "debug_remote.h"
#include "hal/audio.h"
#include "hal/display.h"
#include "hal/factory_reset.h"
#include "hal/haptics.h"
#include "hal/knob.h"
#include "hal/leds.h"
#include "hal/power.h"
#include "hal/storage.h"
#include "hal/touch.h"
#include "hal/usb_pc.h"
#include "net/ai_talk.h"
#include "net/radio_player.h"
#include "net/steps_client.h"
#include "net/update_client.h"
#include "net/weather_client.h"
#include "net/wifi_manager.h"
#include "phone/app_control.h"
#include "phone/chronos_link.h"
#include "ui/ai_view.h"
#include "ui/alerts_view.h"
#include "ui/computer_view.h"
#include "ui/health_view.h"
#include "ui/pc_view.h"
#include "ui/phone_view.h"
#include "ui/radio_view.h"
#include "ui/reset_view.h"
#include "ui/shell.h"
#include "ui/weather_view.h"
#include "ui/wifi_view.h"

namespace {

// Knob pulses per physical click (measured on the board: 1 pulse per click, ~30 clicks per turn).
constexpr int kCountsPerDetent = 1;
constexpr uint32_t kLogPeriodMs = 5000;
constexpr uint32_t kStatusPeriodMs = 1000;

const char* g_display_status = "not started";
const char* g_touch_status = "not started";
const char* g_haptics_status = "not started";
const char* g_knob_status = "not started";
const char* g_sd_status = "not started";

// With USB the battery reading does not show its charge: only the USB icon is shown.
void update_status(lv_timer_t*) {
    // The battery changes slowly: it is measured every 5 s so the % does not jitter.
    static uint32_t last_ms = 0;
    static int mv = 0;
    if (mv == 0 || millis() - last_ms >= kLogPeriodMs) {
        last_ms = millis();
        mv = power_battery_mv();
    }
    const bool external = power_on_usb() || usb_pc_ready() || battery_on_external_power(mv);
    const bool phone = chronos_connected(), pc = ble_pc_connected();
    const std::string left = status_left(external, battery_percent(mv), phone || pc);
    chronos_set_battery(battery_percent(mv), external);
    shell_set_status(left.c_str(), status_right(storage_ok(), wifi_connected(), wifi_rssi(), clock_text()).c_str());
    shell_set_sys(SYS_SD, storage_ok() ? "OK" : "NO");
    shell_set_sys(SYS_WIFI, wifi_connected() ? "OK" : "NO");
    shell_set_sys(SYS_BLUETOOTH, bluetooth_summary(phone, pc).c_str());
    shell_set_sys(SYS_AI, ai_talk_has_key() ? "OK" : "NO");
}

void on_sys_tap(SysRow row) {
    if (row == SYS_AUDIO || row == SYS_MIC) radio_stop();  // the tests need the headphone output
    if (row == SYS_AUDIO) audio_test_beeps();
    if (row == SYS_MIC) audio_test_mic();
    if (row == SYS_BLUETOOTH) pc_view_ask();
    if (row == SYS_WIFI) wifi_view_show();
    if (row == SYS_AI) ai_view_setup_show();
    if (row == SYS_FIND) {
        static uint32_t since = 0;  // the phone stops by itself after 30 s; another tap stops it before
        const bool ring = !since || millis() - since > 30000;
        if (!phone_app_connected()) return shell_toast(tr(Txt::FindPhone), tr(Txt::NeedsApp), 3000);
        since = ring ? millis() : 0;
        haptics_tick();
        phone_app_find(ring);
        if (ring) shell_toast(tr(Txt::FindPhone), tr(Txt::PhoneRings), 4000);
        else shell_hide_toast();
    }
}

// Shows each step of the sound tests on screen.
void show_audio_state(lv_timer_t*) {
    static AudioState last = AudioState::Idle;
    const AudioState s = audio_state();
    if (s == last) return;
    last = s;
    switch (s) {
        case AudioState::Beeping: shell_toast(tr(Txt::SysAudio), tr(Txt::TwoBeeps), 2000); break;
        case AudioState::Recording: shell_toast(tr(Txt::Recording), tr(Txt::SpeakNow), 3200); break;
        case AudioState::Playing: shell_toast(tr(Txt::Listen), tr(Txt::YourVoice), 3500); break;
        case AudioState::Failed: shell_toast(tr(Txt::Failure), tr(Txt::SoundFailed), 4000); break;
        case AudioState::Finding: shell_toast(tr(Txt::HereIAm), tr(Txt::HereHint), 15000); break;
        case AudioState::Idle: break;
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 1500) delay(10);  // with a PC connected, wait for it to enumerate; without one, 1.5 s at most
    Serial.printf("PIPBOY BOOT psram=%u\n", (unsigned)ESP.getPsramSize());
    factory_reset_run();
    if (!display_begin()) {
        g_display_status = "FAILED";
        Serial.println("PIPBOY display init FAILED");
        return;
    }
    g_display_status = "OK";
    g_touch_status = touch_begin() ? "OK" : "FAILED";  // opens the I2C bus (Wire) shared with the DRV2605
    g_haptics_status = haptics_begin(Wire) ? "OK" : "FAILED";
    g_knob_status = knob_begin(kCountsPerDetent) ? "OK" : "FAILED";
    g_sd_status = storage_begin() ? "OK" : "NONE";  // without a card, boot continues
    storage_log_info();
    const bool leds_ok = leds_begin();
    shell_begin();
    shell_set_sys(SYS_LIGHTS, leds_ok ? "OK" : "NO");
    if (!wifi_begin()) Serial.println("PIPBOY wifi task FAILED");
    update_status(nullptr);
    lv_timer_create(update_status, kStatusPeriodMs, nullptr);  // in the LVGL task
    computer_view_begin();
    health_view_begin();
    weather_view_begin();
    weather_client_begin();
    alerts_view_begin();
    phone_view_begin();
    radio_view_begin();
    ai_view_begin();
    pc_view_begin();
    reset_view_begin();
    wifi_view_begin();
    app_control_begin();
    chronos_begin("PIPBOY-KNOB");
    if (!audio_begin()) Serial.println("PIPBOY audio task FAILED");
    radio_begin();  // after the audio, which owns the output
    ai_talk_begin();
    steps_client_begin();
    update_begin();
    shell_set_sys_tap_cb(on_sys_tap);
    shell_set_status_tap_cb(pc_view_ask);
    lv_timer_create(show_audio_state, 100, nullptr);
    debug_remote_begin();
    display_start_ui_task();
    Serial.printf("PIPBOY display OK touch %s haptics %s knob %s sd %s\n", g_touch_status, g_haptics_status,
                  g_knob_status, g_sd_status);
}

void loop() {
    static uint32_t last_ms = 0;
    static uint32_t last_frames = 0;
    const uint32_t now = millis();
    // An update that does not get here, drawing and for half a minute, is undone at the next start.
    static bool kept = false;
    if (!kept && now > 30000 && display_frame_count() > 30) {
        kept = true;
        update_keep_this();
    }
    if (now - last_ms >= kLogPeriodMs && !debug_remote_busy()) {
        const uint32_t frames = display_frame_count();
        const uint32_t fps = (frames - last_frames) * 1000 / (now - last_ms);
        last_ms = now;
        last_frames = frames;
        const int mv = power_battery_mv();
        Serial.printf("display=%s touch=%s haptics=%s knob=%s sd=%s bat=%dmV usb=%s wifi=%d bt=%s time=%s fps=%u heap int=%u (min %u, block %u) psram=%u\n",
                      g_display_status, g_touch_status, g_haptics_status, g_knob_status, g_sd_status, mv,
                      power_on_usb() ? "yes" : "no", (int)wifi_state(),
                      bluetooth_summary(chronos_connected(), ble_pc_connected()).c_str(), clock_text().c_str(), (unsigned)fps,
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
    delay(100);
}
