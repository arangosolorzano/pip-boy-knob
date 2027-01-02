#include "radio_view.h"

#include <Arduino.h>
#include <Preferences.h>
#include <lvgl.h>

#include "hal/haptics.h"
#include "net/radio_player.h"
#include "shell.h"
#include "theme.h"

namespace {

constexpr int kRowH = 34;
constexpr int kRows = 3;  // on screen; the rest, tapping below them
constexpr int kMoreY = 205;  // on the screen, under the rows
constexpr uint32_t kSaveMs = 3000;  // the volume is stored once the knob has been still for a while

lv_obj_t *g_row[kRows], *g_title, *g_status;
std::vector<RadioStation> g_list;
int g_first = 0;  // the station in the first row
std::string g_song;
int g_saved_volume = 0;
uint32_t g_turned_ms = 0;

lv_obj_t* make_text(lv_obj_t* parent, int y, int h, bool dim) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_pos(l, 0, y);
    lv_obj_set_size(l, 246, h);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(l, &font_mono_16, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (dim) lv_obj_add_style(l, &theme_styles().dim, 0);
    lv_label_set_text(l, "");
    return l;
}

void set_text(lv_obj_t* label, const char* s) {
    if (strcmp(lv_label_get_text(label), s) != 0) lv_label_set_text(label, s);
}

void refresh() {
    const RadioState state = radio_state();
    for (int i = 0; i < kRows; ++i) lv_obj_set_state(g_row[i], LV_STATE_CHECKED, g_first + i == radio_station());
    char buf[48];
    const int pages = (g_list.size() + kRows - 1) / kRows;
    snprintf(buf, sizeof(buf), tr(Txt::MoreStations), g_first / kRows + 1, pages);
    set_text(g_title, state != RadioState::Off ? g_song.c_str() : pages > 1 ? buf : tr(Txt::TapStation));
    const Txt what = state == RadioState::Playing ? Txt::Playing : state == RadioState::NoWifi ? Txt::NoWifi : Txt::Tuning;
    if (state == RadioState::Off) snprintf(buf, sizeof(buf), "VOL %d", radio_volume());
    else snprintf(buf, sizeof(buf), "%s · VOL %d", tr(what), radio_volume());
    set_text(g_status, buf);
}

void show_rows() {
    for (int i = 0; i < kRows; ++i) {
        const bool used = g_first + i < static_cast<int>(g_list.size());
        lv_obj_set_hidden(g_row[i], !used);
        if (!used) continue;
        set_text(lv_obj_get_child(g_row[i], 0), g_list[g_first + i].name.c_str());
        set_text(lv_obj_get_child(g_row[i], 1), g_list[g_first + i].detail.c_str());
    }
}

void on_knob(int steps) {
    radio_set_volume(radio_volume() + steps);
    g_turned_ms = millis();
    refresh();
}

void on_tap(lv_obj_t* obj) {
    for (int i = 0; i < kRows; ++i) {
        if (obj != g_row[i]) continue;
        haptics_tick();
        if (radio_station() == g_first + i) radio_stop();
        else radio_play(g_first + i);
        g_song.clear();
        refresh();
        return;
    }
    if (g_list.size() <= kRows || shell_touch_point().y < kMoreY) return;
    haptics_tick();
    g_first = g_first + kRows < static_cast<int>(g_list.size()) ? g_first + kRows : 0;
    show_rows();
    refresh();
}

void on_timer(lv_timer_t*) {
    static uint32_t changes = 0;
    if (changes != radio_stations_changes()) {
        changes = radio_stations_changes();
        g_list = radio_stations();
        g_first = 0;
        show_rows();
    }
    radio_take_title(g_song);
    refresh();
    if (radio_volume() == g_saved_volume || millis() - g_turned_ms < kSaveMs) return;
    g_saved_volume = radio_volume();
    Preferences p;
    if (!p.begin("radio", false)) return;
    p.putUChar("vol", g_saved_volume);
    p.end();
}

}  // namespace

void radio_view_begin() {
    Preferences p;
    if (p.begin("radio", true)) {
        radio_set_volume(p.getUChar("vol", kRadioDefaultVolume));
        p.end();
    }
    g_saved_volume = radio_volume();
    lv_obj_t* page = shell_add_page(TAB_RADIO, Txt::Stations, on_knob, on_tap);
    for (int i = 0; i < kRows; ++i) {
        lv_obj_t* row = g_row[i] = lv_obj_create(page);
        lv_obj_set_size(row, lv_pct(100), kRowH);
        lv_obj_set_pos(row, 0, i * (kRowH + 1));
        lv_obj_set_scrollable(row, false);
        lv_obj_set_clickable(row, true);
        lv_obj_add_style(row, &theme_styles().row, 0);
        lv_obj_add_style(row, &theme_styles().row_selected, LV_STATE_CHECKED);
        lv_obj_t* name = lv_label_create(row);
        lv_label_set_text(name, "");
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_t* detail = lv_label_create(row);
        lv_obj_set_style_text_font(detail, &font_mono_16, 0);
        lv_label_set_text(detail, "");
        lv_obj_align(detail, LV_ALIGN_RIGHT_MID, 0, 0);
    }
    g_title = make_text(page, 112, 44, false);
    g_status = make_text(page, 162, 22, true);
    refresh();
    lv_timer_create(on_timer, 250, nullptr);
}
