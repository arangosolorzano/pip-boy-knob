#include "wifi_view.h"

#include <lvgl.h>

#include <algorithm>

#include "hal/haptics.h"
#include "keyboard_view.h"
#include "net/wifi_manager.h"
#include "shell.h"
#include "theme.h"

namespace {

constexpr int kRowsH = 32 * 6;

lv_obj_t *g_list_page, *g_list_title, *g_list, *g_list_state, *g_list_hint;
lv_obj_t *g_net_page, *g_net_title, *g_net_state, *g_connect, *g_forget, *g_net_hint;
lv_font_t g_row_font;  // text with the signal and lock icons
std::vector<WifiRow> g_rows;
int g_sel = 0;
bool g_was_scanning = false, g_joining = false;
WifiNetwork g_net;  // the chosen one; its password stays only until it connects or the user leaves

lv_obj_t* make_text(lv_obj_t* parent, const lv_font_t* font, int y, int w, bool dim) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (dim) lv_obj_add_style(l, &theme_styles().dim, 0);
    lv_label_set_text(l, "");
    lv_obj_set_size(l, w, lv_font_get_line_height(font));
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

lv_obj_t* make_key(int y) {
    lv_obj_t* key = lv_obj_create(g_net_page);
    lv_obj_set_size(key, 230, 48);
    lv_obj_align(key, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_scrollable(key, false);
    lv_obj_set_clickable(key, true);
    lv_obj_add_style(key, &theme_styles().box, 0);
    lv_obj_set_style_pad_all(key, 0, 0);
    lv_obj_center(lv_label_create(key));
    return key;
}

void drop_password() {
    std::fill(g_net.password.begin(), g_net.password.end(), '\0');
    g_net.password.clear();
}

void select(int index) {
    const int count = static_cast<int>(lv_obj_get_child_count(g_list));
    if (count == 0) return;
    if (g_sel < count) lv_obj_set_state(lv_obj_get_child(g_list, g_sel), LV_STATE_CHECKED, false);
    g_sel = std::clamp(index, 0, count - 1);
    lv_obj_t* row = lv_obj_get_child(g_list, g_sel);
    lv_obj_set_state(row, LV_STATE_CHECKED, true);
    lv_obj_scroll_to_view(row, LV_ANIM_OFF);
}

void add_row(const char* name, const std::string& value) {
    shell_add_row(g_list, name, value.c_str());
    lv_obj_t* row = lv_obj_get_child(g_list, -1);
    lv_obj_set_state(row, LV_STATE_CHECKED, false);
    lv_obj_t* label = lv_obj_get_child(row, 0);
    lv_obj_set_size(label, 192, lv_font_get_line_height(&font_mono_20));
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
}

void fill_list() {
    g_rows = wifi_rows(wifi_found(), wifi_saved(), wifi_current());
    if (!g_rows.empty() && g_rows[0].connected && !g_rows[0].rssi) g_rows[0].rssi = wifi_rssi();  // before the first scan
    lv_obj_clean(g_list);
    for (const WifiRow& r : g_rows) {
        const std::string mark = r.connected ? "OK" : r.saved ? "·" : r.secured ? ICON_LOCK : "";
        add_row(r.ssid.c_str(), mark + " " + (r.rssi ? wifi_icon(r.rssi) : ICON_WIFI_OFF));
    }
    add_row(tr(Txt::ScanAgain), "");
    select(0);
}

void open_list();

void show_join() {
    lv_label_set_text(g_net_title, g_net.ssid.c_str());
    lv_label_set_text(g_net_state, tr(Txt::Connecting));
    lv_obj_set_hidden(g_connect, true);
    lv_obj_set_hidden(g_forget, true);
    g_joining = true;
}

void on_net_tap(lv_obj_t* obj) {
    if (g_joining || (obj != g_connect && obj != g_forget)) return;
    haptics_tick();
    if (obj == g_forget) {
        wifi_forget(g_net.ssid);
        open_list();
        return;
    }
    wifi_join_saved(g_net.ssid);
    show_join();
}

// While it connects, holding only leaves the screen: the attempt goes on.
void on_net_hold(lv_obj_t*) {
    g_joining = false;
    drop_password();
    open_list();
}

void open_net(bool saved_page) {
    lv_label_set_text(g_net_title, g_net.ssid.c_str());
    const bool connected = wifi_current() == g_net.ssid;
    lv_label_set_text(g_net_state, tr(connected ? Txt::Connected : Txt::Saved));
    lv_label_set_text(lv_obj_get_child(g_connect, 0), tr(Txt::Connect));
    lv_label_set_text(lv_obj_get_child(g_forget, 0), tr(Txt::Forget));
    lv_label_set_text(g_net_hint, tr(Txt::HoldBack));
    lv_obj_set_hidden(g_connect, !saved_page || connected);
    lv_obj_set_hidden(g_forget, !saved_page);
    shell_open_modal(g_net_page, nullptr, on_net_tap, on_net_hold);
}

void join_new() {
    open_net(false);
    wifi_join(g_net);
    show_join();
}

void on_password(bool ok, const std::string& text);

void ask_password() {
    keyboard_view_open(g_net.ssid.c_str(), g_net.password, kWifiPasswordMax, true, on_password);
}

void on_password(bool ok, const std::string& text) {
    if (!ok) {
        drop_password();
        open_list();
        return;
    }
    g_net.password = text;
    if (text.size() < kWifiPasswordMin) {
        shell_toast(g_net.ssid.c_str(), tr(Txt::ShortPassword), 2500);
        ask_password();
        return;
    }
    join_new();
}

void on_list_tap(lv_obj_t* obj) {
    if (lv_obj_get_parent(obj) != g_list) return;
    haptics_tick();
    const int i = lv_obj_get_index(obj);
    select(i);
    if (i >= static_cast<int>(g_rows.size())) {
        wifi_scan();
        return;
    }
    drop_password();
    g_net = {g_rows[i].ssid, "", 0};
    if (g_rows[i].saved) open_net(true);
    else if (g_rows[i].secured) ask_password();
    else join_new();
}

void on_list_hold(lv_obj_t*) { shell_close_modal(); }
void on_list_knob(int steps) { select(g_sel + steps); }

void open_list() {
    lv_label_set_text(g_list_title, tr(Txt::SysWifi));
    lv_label_set_text(g_list_hint, tr(Txt::HoldBack));
    fill_list();
    shell_open_modal(g_list_page, on_list_knob, on_list_tap, on_list_hold);
}

void end_join(WifiJoin result) {
    g_joining = false;
    if (result == WifiJoin::Done || result == WifiJoin::NotSaved) {
        drop_password();
        haptics_alert();
        shell_toast(g_net.ssid.c_str(), tr(result == WifiJoin::Done ? Txt::Connected : Txt::NotSaved), 2500);
        open_list();
        return;
    }
    const Txt why = result == WifiJoin::BadPassword ? Txt::BadPassword : result == WifiJoin::NotFound ? Txt::NotFound : Txt::NoAnswer;
    shell_toast(g_net.ssid.c_str(), tr(why), 3500);
    if (!g_net.password.empty()) ask_password();  // to correct it without typing it all again
    else open_list();
}

void on_timer(lv_timer_t*) {
    if (!wifi_view_open()) return;
    const bool scanning = wifi_scanning();
    if (shell_modal() == g_list_page) {
        // The list also follows a network that connects or is forgotten.
        static std::string current;
        static size_t saved = 0;
        const std::string now = wifi_current();
        const size_t count = wifi_saved().size();
        if (g_was_scanning != scanning || now != current || count != saved) {
            const int sel = g_sel;
            fill_list();
            select(sel);
        }
        current = now;
        saved = count;
        const char* state = tr(scanning ? Txt::Scanning : Txt::TapNetwork);
        if (strcmp(lv_label_get_text(g_list_state), state) != 0) lv_label_set_text(g_list_state, state);
    }
    g_was_scanning = scanning;
    if (g_joining && wifi_join_state() != WifiJoin::Trying) end_join(wifi_join_state());
}

}  // namespace

bool wifi_view_open() {
    lv_obj_t* m = shell_modal();
    return m && (m == g_list_page || m == g_net_page || keyboard_view_active());
}

void wifi_view_show() {
    wifi_scan();
    open_list();
}

void wifi_view_begin() {
    g_row_font = font_mono_20;
    g_row_font.fallback = &font_icons_20;

    g_list_page = shell_add_modal();
    g_list_title = make_text(g_list_page, &font_mono_28, 24, 200, false);
    g_list = lv_obj_create(g_list_page);
    lv_obj_set_size(g_list, 266, kRowsH + 4);
    lv_obj_align(g_list, LV_ALIGN_TOP_MID, 0, 66);
    lv_obj_add_style(g_list, &theme_styles().frame, 0);
    lv_obj_add_style(g_list, &theme_styles().scrollbar, LV_PART_SCROLLBAR);
    lv_obj_set_style_text_font(g_list, &g_row_font, 0);
    lv_obj_set_flex_flow(g_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(g_list, LV_DIR_VER);
    g_list_state = make_text(g_list_page, &font_mono_16, 272, 240, false);
    g_list_hint = make_text(g_list_page, &font_mono_16, 298, 200, true);

    g_net_page = shell_add_modal();
    g_net_title = make_text(g_net_page, &font_mono_20, 76, 270, false);
    g_net_state = make_text(g_net_page, &font_mono_16, 112, 270, true);
    g_connect = make_key(150);
    g_forget = make_key(212);
    g_net_hint = make_text(g_net_page, &font_mono_16, 284, 220, true);

    keyboard_view_begin();
    lv_timer_create(on_timer, 200, nullptr);
}
