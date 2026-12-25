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
constexpr uint32_t kSaveMs = 3000;  // the volume is stored once the knob has been still for a while

lv_obj_t *g_row[kStationCount], *g_title, *g_status;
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
    for (int i = 0; i < kStationCount; ++i) lv_obj_set_state(g_row[i], LV_STATE_CHECKED, i == radio_station());
    set_text(g_title, state == RadioState::Off ? tr(Txt::TapStation) : g_song.c_str());
    char buf[48];
    const Txt what = state == RadioState::Playing ? Txt::Playing : state == RadioState::NoWifi ? Txt::NoWifi : Txt::Tuning;
    if (state == RadioState::Off) snprintf(buf, sizeof(buf), "VOL %d", radio_volume());
    else snprintf(buf, sizeof(buf), "%s · VOL %d", tr(what), radio_volume());
    set_text(g_status, buf);
}

void on_knob(int steps) {
    radio_set_volume(radio_volume() + steps);
    g_turned_ms = millis();
    refresh();
}

void on_tap(lv_obj_t* obj) {
    for (int i = 0; i < kStationCount; ++i) {
        if (obj != g_row[i]) continue;
        haptics_tick();
        if (radio_station() == i) radio_stop();
        else radio_play(i);
        g_song.clear();
        refresh();
    }
}

void on_timer(lv_timer_t*) {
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
    for (int i = 0; i < kStationCount; ++i) {
        lv_obj_t* row = g_row[i] = lv_obj_create(page);
        lv_obj_set_size(row, lv_pct(100), kRowH);
        lv_obj_set_pos(row, 0, i * (kRowH + 1));
        lv_obj_set_scrollable(row, false);
        lv_obj_set_clickable(row, true);
        lv_obj_add_style(row, &theme_styles().row, 0);
        lv_obj_add_style(row, &theme_styles().row_selected, LV_STATE_CHECKED);
        lv_obj_t* name = lv_label_create(row);
        lv_label_set_text_static(name, kStations[i].name);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_t* detail = lv_label_create(row);
        lv_obj_set_style_text_font(detail, &font_mono_16, 0);
        lv_label_set_text_static(detail, kStations[i].detail);
        lv_obj_align(detail, LV_ALIGN_RIGHT_MID, 0, 0);
    }
    g_title = make_text(page, 112, 44, false);
    g_status = make_text(page, 162, 22, true);
    refresh();
    lv_timer_create(on_timer, 250, nullptr);
}
