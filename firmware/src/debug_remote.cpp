#include "debug_remote.h"

#include <Arduino.h>
#include <lvgl.h>

#include <atomic>

#include "command_line.h"
#include "config_files.h"
#include "hal/audio.h"
#include "hal/leds.h"
#include "hal/storage.h"
#include "net/ai_talk.h"
#include "net/steps_client.h"
#include "net/wifi_manager.h"
#include "phone/chronos_link.h"
#include "ui/keyboard_view.h"
#include "ui/shell.h"

namespace {

std::atomic<bool> g_busy{false};
bool g_acting = false;  // only the LVGL task

void send_snapshot() {
    keyboard_view_mask(true);  // a password must not leave the board in a screenshot
    lv_draw_buf_t* snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
    keyboard_view_mask(false);
    if (!snap) {
        Serial.println("[remote] snapshot FAILED");
        return;
    }
    g_busy = true;
    delay(20);  // let another task finish the line it is writing
    const size_t row_bytes = snap->header.w * 2;
    Serial.printf("\nSNAP %u %u\n", (unsigned)snap->header.w, (unsigned)snap->header.h);
    for (uint32_t y = 0; y < snap->header.h; ++y) {
        const uint8_t* p = snap->data + y * snap->header.stride;
        size_t sent = 0;
        for (int tries = 0; sent < row_bytes && tries < 50; ++tries) sent += Serial.write(p + sent, row_bytes - sent);
    }
    Serial.flush();
    g_busy = false;
    lv_draw_buf_destroy(snap);
}

// "@W<wifi|settings|steps> <bytes>\n" followed by the contents. The contents are never written to Serial.
void receive_config(const String& header) {
    Serial.setTimeout(1000);
    const int space = header.indexOf(' ');
    const String kind = header.substring(0, space);
    const size_t len = header.substring(space + 1).toInt();
    const char* path = kind == "wifi" ? kWifiFile : (kind == "settings" ? kSettingsFile : nullptr);
    const bool steps = kind == "steps";  // straight to the internal memory, never to the card
    static char* const buf = static_cast<char*>(ps_malloc(kConfigMaxBytes + 1));  // PSRAM: internal memory is scarce
    const size_t got = buf && (path || steps) && space > 0 && len > 0 && len <= kConfigMaxBytes ? Serial.readBytes(buf, len) : 0;
    bool ok = got > 0 && got == len;
    if (buf) buf[got] = 0;
    if (ok) ok = steps ? steps_client_set_account(steps_account(buf)) : storage_write_text(path, buf);
    if (buf) memset(buf, 0, kConfigMaxBytes + 1);  // it may hold passwords
    if (ok && !steps) wifi_reload();
    Serial.printf("\n[remote] config %s\n", ok ? "OK" : "FAILED");
}

// "@D<folder>\n": deletes a folder from the root of the SD card.
void remove_card_folder(const String& name) {
    const bool ok = storage_remove_folder(name.c_str());
    Serial.printf("\n[remote] delete %s %s\n", name.c_str(), ok ? "OK" : "FAILED");
}

// "@T<x>,<y>\n": taps any point.
void gesture(Gesture g, int x, int y);
void tap_point(const String& at) {
    const int comma = at.indexOf(',');
    if (comma > 0) gesture(Gesture::Tap, at.substring(0, comma).toInt(), at.substring(comma + 1).toInt());
}

// "@G<tab>,<subtab>\n": opens that page, without going through others.
void open_page(const String& to) {
    const int comma = to.indexOf(',');
    if (comma > 0) shell_go_to(to.substring(0, comma).toInt(), to.substring(comma + 1).toInt());
}

// "@A<piece>\n": a piece of a message of the Android app (docs/android-app.md), to test it without a phone. Each byte is
// two characters from '0' to '?'.
void receive_app_message(const String& line) {
    uint8_t piece[100];
    const size_t len = line.length() / 2;
    bool ok = len > 0 && line.length() % 2 == 0 && len <= sizeof(piece);
    for (size_t i = 0; ok && i < len; ++i) {
        const int high = line[i * 2] - '0', low = line[i * 2 + 1] - '0';
        ok = high >= 0 && high < 16 && low >= 0 && low < 16;
        piece[i] = high << 4 | (low & 15);
    }
    if (ok) phone_app_test(piece, len);
    Serial.printf("\n[remote] app %s\n", ok ? "OK" : "FAILED");
}

// A gesture or a turn of the knob that nobody made by hand.
void gesture(Gesture g, int x, int y) {
    g_acting = true;
    shell_on_gesture(g, x, y);
    g_acting = false;
}

void run(const std::string& command) {
    const String args = command.c_str() + 1;
    // What changes something that lasts, or opens the microphone, needs its whole name.
    if (command == "pcservice on") return ble_pc_set_service(true);
    if (command == "pcservice off") return ble_pc_set_service(false);
    if (command == "erase") return gesture(Gesture::LongPress, 180, 204);  // holds the button of the RESET page
    if (command == "mictest") return audio_test_mic();
    switch (command[0]) {
        case 'T': return tap_point(args);
        case 'D': return remove_card_folder(args);
        case 'W': return receive_config(args);
        case 'G': return open_page(args);
        case 'A': return receive_app_message(args);
        default: break;
    }
    if (command.size() != 1) return;
    switch (command[0]) {
        case 'l': gesture(Gesture::SwipeLeft, 250, 180); break;
        case 'r': gesture(Gesture::SwipeRight, 110, 180); break;
        case 'u': gesture(Gesture::SwipeUpFromBottom, 180, 340); break;
        case 'd': gesture(Gesture::SwipeDown, 180, 60); break;
        case 'h': gesture(Gesture::LongPress, 180, 310); break;
        case 't': gesture(Gesture::Tap, 180, 25); break;   // top arc; on AI it cannot open the microphone
        case 'b': gesture(Gesture::Tap, 180, 325); break;  // bottom arc: asks for PC mode
        case 'c': gesture(Gesture::Tap, 180, 259); break;  // list row, RESET in the panel, CANCEL in its page
        case 'm': gesture(Gesture::Tap, 180, 187); break;  // THEME in the panel
        case 'e': gesture(Gesture::Tap, 180, 292); break;  // EXIT in PC mode
        case 'g': gesture(Gesture::Tap, 180, 223); break;  // LANGUAGE in the panel
        case 'y': gesture(Gesture::Tap, 180, 206); break;  // LIGHTS in the panel
        case 'i': gesture(Gesture::Tap, 180, 111); break;  // first row of a page
        case 'j': gesture(Gesture::Tap, 180, 147); break;  // second one; 'm' taps the third
        case 'x': leds_test_pattern(); break;
        case 'a': audio_test_beeps(); break;
        case '+': shell_on_knob(1); break;
        case '-': shell_on_knob(-1); break;
        case 'n': shell_toast("NOTICE", "Test message: áéíóú ñ ¿? ¡!", 3000); break;
        case 'q': ai_talk_sample(); break;
        case 'p': send_snapshot(); break;
        case 'f': storage_log_files(); break;
        default: break;
    }
}

void poll_cb(lv_timer_t*) {
    static CommandLine line;
    std::string command;
    while (Serial.available()) {
        if (line.feed(static_cast<char>(Serial.read()), command)) run(command);
    }
}

}  // namespace

void debug_remote_begin() { lv_timer_create(poll_cb, 20, nullptr); }
bool debug_remote_busy() { return g_busy; }
bool debug_remote_acting() { return g_acting; }
