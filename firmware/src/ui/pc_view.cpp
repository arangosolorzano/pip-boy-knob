#include "pc_view.h"

#include <Arduino.h>
#include <lvgl.h>

#include "hal/haptics.h"
#include "hal/power.h"
#include "hal/usb_pc.h"
#include "phone/chronos_link.h"
#include "shell.h"
#include "status_line.h"
#include "theme.h"
#include "usb_prompt.h"
#include "ai_view.h"
#include "wifi_view.h"

namespace {

lv_obj_t *g_ask, *g_ask_title, *g_ask_link, *g_mobile, *g_pc;
lv_obj_t *g_page, *g_title, *g_state, *g_hint, *g_mute, *g_exit, *g_key[3];
bool g_ble = false;  // link of the question or of the PC mode page: Bluetooth or USB

lv_obj_t* make_label(lv_obj_t* parent, const lv_font_t* font, int y, bool dim) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (dim) lv_obj_add_style(l, &theme_styles().dim, 0);
    lv_label_set_text(l, "");
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

lv_obj_t* make_key(lv_obj_t* parent, int x, int y, int w, int h, const lv_font_t* font) {
    lv_obj_t* key = lv_obj_create(parent);
    lv_obj_set_size(key, w, h);
    lv_obj_align(key, LV_ALIGN_TOP_MID, x, y);
    lv_obj_set_scrollable(key, false);
    lv_obj_set_clickable(key, true);
    lv_obj_add_style(key, &theme_styles().box, 0);
    lv_obj_set_style_pad_all(key, 0, 0);
    lv_obj_t* l = lv_label_create(key);
    lv_obj_set_style_text_font(l, font, 0);
    lv_label_set_text(l, "");
    lv_obj_center(l);
    return key;
}

void set_text(lv_obj_t* label, const char* s) {
    if (strcmp(lv_label_get_text(label), s) != 0) lv_label_set_text(label, s);
}

void refresh() {
    set_text(g_ask_title, tr(Txt::PcFound));
    set_text(g_ask_link, tr(g_ble ? Txt::ViaBluetooth : Txt::ViaUsb));
    set_text(lv_obj_get_child(g_mobile, 0), tr(Txt::MobileMode));
    set_text(lv_obj_get_child(g_pc, 0), tr(Txt::PcMode));
    set_text(g_title, tr(Txt::PcMode));
    set_text(g_state, tr((g_ble ? ble_pc_connected() : usb_pc_ready()) ? Txt::Connected : Txt::Waiting));
    set_text(g_hint, tr(Txt::KnobVolume));
    set_text(lv_obj_get_child(g_mute, 0), tr(Txt::Mute));
    set_text(lv_obj_get_child(g_exit, 0), tr(Txt::Exit));
}

void on_page_knob(int steps) {
    if (g_ble) ble_pc_volume(steps);
    else usb_pc_volume(steps);
}

void send_key(PcKey key) {
    if (g_ble) ble_pc_key(key);
    else usb_pc_key(key);
}

void on_page_tap(lv_obj_t* obj) {
    constexpr PcKey keys[] = {PcKey::Previous, PcKey::Toggle, PcKey::Next};
    for (int i = 0; i < 3; ++i) {
        if (obj == g_key[i]) send_key(keys[i]);
    }
    if (obj == g_mute) send_key(PcKey::Mute);
    if (obj == g_exit) {
        if (g_ble) shell_close_modal();  // over Bluetooth there is nothing to switch back
        else usb_pc_exit();
    }
    haptics_tick();
}

void on_ask_tap(lv_obj_t* obj) {
    if (obj != g_mobile && obj != g_pc) return;
    haptics_tick();
    shell_close_modal();
    if (obj == g_mobile) {
        shell_go_to(TAB_WEATHER);  // clock and weather
        return;
    }
    if (g_ble || usb_pc_begin()) shell_open_modal(g_page, on_page_knob, on_page_tap);
    else shell_toast(tr(Txt::Failure), tr(Txt::PcMode), 4000);
}

void ask(bool ble) {
    g_ble = ble;
    refresh();
    haptics_alert();
    shell_open_modal(g_ask, nullptr, on_ask_tap);
}

void on_timer(lv_timer_t*) {
    static UsbPrompt usb_prompt(usb_pc_just_exited());
    static UsbPrompt ble_prompt(false, 5000);  // time to find out whether it is the phone
    refresh();
    if (usb_pc_active() || wifi_view_open() || ai_view_setup_open()) return;  // a setup is not interrupted: it asks afterwards
    const bool usb = PIPBOY_PC_MODE && power_on_usb(), ble = ble_pc_connected();
    const bool ask_usb = usb_prompt.update(usb, millis()), ask_ble = ble_prompt.update(ble, millis());
    if ((ask_usb || ask_ble) && shell_modal() != g_page) ask(!ask_usb);
    // The question waits for an answer. If its link goes away it moves to the other one, or closes.
    if (shell_modal() != g_ask || (g_ble ? ble : usb)) return;
    if (ble || usb) g_ble = ble;
    else shell_close_modal();
}

}  // namespace

void pc_view_ask() {
    const bool ble = ble_pc_connected();
    if (ble || (PIPBOY_PC_MODE && power_on_usb())) ask(ble);
    else shell_toast(tr(Txt::PcMode), tr(Txt::Disconnected), 2500);
}

void pc_view_begin() {
    g_ask = shell_add_modal();
    g_ask_title = make_label(g_ask, &font_mono_20, 88, false);
    g_ask_link = make_label(g_ask, &font_mono_16, 122, true);
    g_mobile = make_key(g_ask, 0, 163, 230, 48, &font_mono_20);
    g_pc = make_key(g_ask, 0, 235, 230, 48, &font_mono_20);

    g_page = shell_add_modal();
    g_title = make_label(g_page, &font_mono_28, 36, false);
    g_state = make_label(g_page, &font_mono_16, 76, true);
    for (int i = 0; i < 3; ++i) {
        g_key[i] = make_key(g_page, (i - 1) * 92, 110, 82, 60, &font_media_36);
        lv_label_set_text_static(lv_obj_get_child(g_key[i], 0), i == 0 ? ICON_PREV : i == 1 ? ICON_PLAY_PAUSE : ICON_NEXT);
    }
    g_mute = make_key(g_page, 0, 184, 180, 44, &font_mono_20);
    g_hint = make_label(g_page, &font_mono_16, 240, true);
    g_exit = make_key(g_page, 0, 272, 130, 40, &font_mono_20);
    refresh();
    lv_timer_create(on_timer, 250, nullptr);
}
