#include "phone_view.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include "alerts_view.h"
#include "hal/haptics.h"
#include "phone/app_control.h"
#include "phone/chronos_link.h"
#include "phone_text.h"
#include "shell.h"
#include "status_line.h"
#include "theme.h"

namespace {

constexpr int kIconScale = 2;
constexpr int kIconPx = PhoneNav::kIconSize * kIconScale;

lv_obj_t *g_nav_icon, *g_nav_title, *g_nav_dir, *g_nav_eta;
lv_obj_t *g_music_title, *g_music_artist, *g_music_app, *g_music_hint;
lv_obj_t* g_key[3];  // previous, play/pause, next
lv_image_dsc_t g_icon_dsc = {};
uint8_t* g_icon_px = nullptr;
lv_style_t g_icon_style;

lv_obj_t* make_text(lv_obj_t* page, int x, int y, int w, int h, const lv_font_t* font) {
    lv_obj_t* l = lv_label_create(page);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w, h);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(l, font, 0);
    lv_label_set_text(l, "");
    return l;
}

void show_nav(const PhoneNav& n) {
    lv_label_set_text(g_nav_title, n.active ? n.title.c_str() : tr(Txt::NoRoute));
    lv_label_set_text(g_nav_dir, n.active ? n.directions.c_str() : tr(Txt::StartRoute));
    std::string foot;
    if (n.active) {
        for (const std::string* s : {&n.distance, &n.duration, &n.eta}) {
            if (s->empty()) continue;
            if (!foot.empty()) foot += " · ";
            foot += *s;
        }
    }
    lv_label_set_text(g_nav_eta, foot.c_str());
    const bool icon = n.active && n.has_icon && g_icon_px;
    if (icon) {
        expand_icon(n.icon, PhoneNav::kIconSize, PhoneNav::kIconSize, kIconScale, g_icon_px);
        lv_image_cache_drop(&g_icon_dsc);
        lv_obj_invalidate(g_nav_icon);
    }
    lv_obj_set_hidden(g_nav_icon, !icon);
}

void show_music(const PhoneMusic& m) {
    const bool any = !m.title.empty();
    lv_label_set_text(g_music_title, any ? m.title.c_str() : tr(Txt::NoMusic));
    lv_label_set_text(g_music_artist, m.artist.c_str());
    lv_label_set_text(g_music_app, any ? (std::string(tr(m.playing ? Txt::Playing : Txt::Paused)) + " · " + m.app).c_str() : "");
    lv_label_set_text_static(lv_obj_get_child(g_key[1], 0), m.playing ? ICON_PAUSE : ICON_PLAY);
    lv_label_set_text_static(g_music_hint, tr(Txt::KnobVolume));
}

void on_music_tap(lv_obj_t* obj) {
    constexpr MediaKey keys[] = {MediaKey::Previous, MediaKey::Toggle, MediaKey::Next};
    for (int i = 0; i < 3; ++i) {
        if (obj != g_key[i]) continue;
        haptics_tick();
        chronos_media(keys[i]);
    }
}

void poll_cb(lv_timer_t*) {
    static bool was_connected = false;
    const bool connected = chronos_connected();
    if (connected != was_connected) {
        was_connected = connected;
        if (!quiet_hours_now()) shell_toast(tr(Txt::Phone), tr(connected ? Txt::Connected : Txt::Disconnected), 2500);
    }
    static bool code_shown = false;
    uint32_t code = 0;
    if (chronos_take_pair_code(code)) {
        if (code != kNoPairCode) {
            char title[24];
            snprintf(title, sizeof(title), tr(Txt::PairCode), (unsigned)code);
            haptics_alert();
            shell_toast(title, tr(Txt::PairHint), 40000);
        } else if (code_shown && !connected) {
            shell_hide_toast();
        }
        code_shown = code != kNoPairCode;
    }
    static uint32_t ringing_ms = 0;  // when the call on screen arrived; 0 without one
    if (chronos_take_call_over() && ringing_ms && millis() - ringing_ms < 15000) {
        shell_hide_toast();
        ringing_ms = 0;
    }
    PhoneAlert alert;
    if (chronos_take_alert(alert)) {
        alerts_view_add(alert);
        if (alert.call || !quiet_hours_now()) {
            haptics_alert();
            ringing_ms = alert.call ? millis() : 0;
            shell_toast(alert.call ? tr(Txt::Call) : alert.app.c_str(), alert.text.c_str(), alert.call ? 15000 : 5000);
        }
    }
    // The latest data is kept to write it again if the language changes.
    static PhoneMusic music;
    static PhoneNav nav;
    static Lang lang = language();
    const bool relabel = lang != language();
    lang = language();
    if (chronos_take_music(music) || relabel) show_music(music);
    if (chronos_take_nav(nav) || relabel) show_nav(nav);

    static Theme theme = Theme::Green;
    static bool first = true;
    if (first || theme != theme_current()) {
        first = false;
        theme = theme_current();
        lv_style_set_image_recolor(&g_icon_style, theme_colors().primary);
        lv_obj_report_style_change(&g_icon_style);
    }
}

}  // namespace

void phone_view_begin() {
    lv_obj_t* nav = shell_add_page(TAB_MAP, Txt::Nav);
    g_icon_px = static_cast<uint8_t*>(heap_caps_calloc(1, kIconPx * kIconPx, MALLOC_CAP_SPIRAM));
    g_icon_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    g_icon_dsc.header.cf = LV_COLOR_FORMAT_A8;
    g_icon_dsc.header.w = kIconPx;
    g_icon_dsc.header.h = kIconPx;
    g_icon_dsc.header.stride = kIconPx;
    g_icon_dsc.data_size = kIconPx * kIconPx;
    g_icon_dsc.data = g_icon_px;
    lv_style_init(&g_icon_style);
    lv_style_set_image_recolor_opa(&g_icon_style, LV_OPA_COVER);
    g_nav_icon = lv_image_create(nav);
    lv_obj_add_style(g_nav_icon, &g_icon_style, 0);
    lv_image_set_src(g_nav_icon, &g_icon_dsc);
    lv_obj_set_pos(g_nav_icon, 0, 4);
    g_nav_title = make_text(nav, 104, 12, 146, 72, &font_mono_28);
    g_nav_dir = make_text(nav, 4, 106, 246, 46, &font_mono_16);
    g_nav_eta = make_text(nav, 4, 160, 246, 24, &font_mono_16);
    lv_obj_add_style(g_nav_eta, &theme_styles().dim, 0);

    lv_obj_t* music = shell_add_page(TAB_RADIO, Txt::Phone, chronos_volume, on_music_tap);
    g_music_title = make_text(music, 4, 4, 246, 52, &font_mono_20);
    g_music_artist = make_text(music, 4, 60, 246, 22, &font_mono_16);
    g_music_app = make_text(music, 4, 82, 246, 22, &font_mono_16);
    lv_obj_add_style(g_music_app, &theme_styles().dim, 0);
    for (int i = 0; i < 3; ++i) {
        lv_obj_t* key = lv_obj_create(music);
        lv_obj_set_size(key, 74, 48);
        lv_obj_set_pos(key, 4 + i * 84, 110);
        lv_obj_set_scrollable(key, false);
        lv_obj_set_clickable(key, true);
        lv_obj_add_style(key, &theme_styles().box, 0);
        lv_obj_set_style_pad_all(key, 0, 0);
        lv_obj_t* icon = lv_label_create(key);
        lv_obj_set_style_text_font(icon, &font_media_36, 0);
        lv_label_set_text_static(icon, i == 0 ? ICON_PREV : i == 1 ? ICON_PLAY : ICON_NEXT);
        lv_obj_center(icon);
        g_key[i] = key;
    }
    g_music_hint = make_text(music, 4, 164, 246, 22, &font_mono_16);
    lv_obj_set_style_text_align(g_music_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_style(g_music_hint, &theme_styles().dim, 0);

    show_nav(PhoneNav());
    show_music(PhoneMusic());
    lv_timer_create(poll_cb, 100, nullptr);
}
