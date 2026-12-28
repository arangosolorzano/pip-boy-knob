#include "ai_view.h"

#include <Arduino.h>
#include <lvgl.h>

#include "hal/haptics.h"
#include "net/ai_setup_page.h"
#include "net/ai_talk.h"
#include "net/radio_player.h"
#include "net/wifi_manager.h"
#include "shell.h"
#include "theme.h"

namespace {

constexpr int kBoxY = 76, kBoxH = 76;

lv_obj_t *g_page, *g_status, *g_heard, *g_box, *g_said, *g_hint, *g_setup_key;
lv_obj_t *g_setup, *g_setup_title, *g_setup_hint, *g_qr, *g_url, *g_code, *g_back;
uint32_t g_turned_ms = 0;

lv_obj_t* make_text(lv_obj_t* parent, const lv_font_t* font, int y, int w, int h, bool dim) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (dim) lv_obj_add_style(l, &theme_styles().dim, 0);
    lv_label_set_text(l, "");
    lv_obj_set_width(l, w);
    if (h) {
        lv_obj_set_height(l, h);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    }
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

void set_text(lv_obj_t* l, const std::string& s) {
    if (s != lv_label_get_text(l)) lv_label_set_text(l, s.c_str());
}

const char* error_text(AiError e) {
    switch (e) {
        case AiError::NoWifi: return tr(Txt::NoWifi);
        case AiError::Key: return tr(Txt::AiBadKey);
        case AiError::Quota: return tr(Txt::AiQuota);
        case AiError::Lost: return tr(Txt::AiLost);
        case AiError::Sound: return tr(Txt::AiNoSound);
        case AiError::None: break;
    }
    return "";
}

// --- Setup screen ---

void close_setup() {
    ai_setup_page_stop();
    shell_close_modal();
}
void on_setup_hold(lv_obj_t*) { close_setup(); }

void open_setup() {
    ai_talk_stop();
    if (!wifi_connected()) {
        shell_toast(tr(Txt::SetUp), tr(Txt::NoWifi), 2500);
        return;
    }
    if (!ai_setup_page_start()) {
        shell_toast(tr(Txt::SetUp), tr(Txt::Failure), 2500);
        return;
    }
    const std::string url = ai_setup_page_url(), code = ai_setup_page_code(), full = url + "/?c=" + code;
    lv_label_set_text(g_setup_title, tr(Txt::SetUp));
    lv_label_set_text(g_setup_hint, tr(Txt::AiOpenPage));
    lv_qrcode_set_dark_color(g_qr, lv_color_black());
    lv_qrcode_set_light_color(g_qr, theme_colors().primary);
    lv_qrcode_update(g_qr, full.c_str(), full.size());
    lv_label_set_text(g_url, url.c_str());
    lv_label_set_text_fmt(g_code, "%s %s", tr(Txt::Code), code.c_str());
    lv_label_set_text(g_back, tr(Txt::HoldBack));
    shell_open_modal(g_setup, nullptr, nullptr, on_setup_hold);
}

void poll_setup() {
    std::string key;
    if (ai_setup_page_take(key)) {
        const bool ok = ai_talk_set_key(key);
        std::fill(key.begin(), key.end(), '\0');
        delay(300);  // the browser gets its answer before the page goes away
        close_setup();
        if (ok) shell_go_to(TAB_AI);
        haptics_alert();
        shell_toast(tr(Txt::TabAi), tr(ok ? Txt::AiReady : Txt::Failure), 3000);
    } else if (ai_setup_page_locked() || !wifi_connected()) {
        close_setup();
        shell_toast(tr(Txt::SetUp), tr(wifi_connected() ? Txt::Failure : Txt::NoWifi), 3000);
    }
}

// --- Tab ---

void refresh() {
    const AiState state = ai_talk_state();
    const bool off = state == AiState::Off, has_key = ai_talk_has_key();
    const Txt what = state == AiState::Connecting  ? Txt::AiConnecting
                     : state == AiState::Listening ? Txt::AiListening
                     : state == AiState::Speaking  ? Txt::AiSpeaking
                                                   : Txt::TapTalk;
    set_text(g_status, off && !has_key ? "" : tr(what));
    lv_obj_set_state(g_status, LV_STATE_CHECKED, state == AiState::Listening);
    std::string heard, said;
    ai_talk_text(heard, said);
    const char* problem = off ? (has_key ? error_text(ai_talk_error()) : tr(Txt::AiNoKey)) : "";
    set_text(g_heard, problem[0] ? problem : heard);
    set_text(g_said, said);
    char volume[16];
    snprintf(volume, sizeof(volume), "VOL %d", radio_volume());
    set_text(g_hint, volume);
    set_text(lv_obj_get_child(g_setup_key, 0), tr(Txt::SetUp));
    lv_obj_set_hidden(g_setup_key, !off || has_key);
    lv_obj_set_hidden(g_hint, off);
    if (state == AiState::Speaking) {  // the text follows the voice
        const int extra = lv_obj_get_height(g_said) - kBoxH;
        if (extra > 0) lv_obj_scroll_to_y(g_box, extra * ai_talk_progress() / 100, LV_ANIM_OFF);
    }
}

void on_tap(lv_obj_t* obj) {
    haptics_tick();
    if (obj == g_setup_key || !ai_talk_has_key()) {
        open_setup();
        return;
    }
    if (ai_talk_state() == AiState::Off) ai_talk_start();
    else ai_talk_stop();
}

// During a conversation, the volume; afterwards, the text of the last answer.
void on_knob(int steps) {
    if (ai_talk_state() != AiState::Off) {
        radio_set_volume(radio_volume() + steps);
        refresh();
        return;
    }
    const int extra = lv_obj_get_height(g_said) - kBoxH;
    if (extra > 0) lv_obj_scroll_to_y(g_box, LV_CLAMP(0, lv_obj_get_scroll_y(g_box) + steps * 20, extra), LV_ANIM_OFF);
}

void on_timer(lv_timer_t*) {
    if (ai_view_setup_open()) poll_setup();
    const bool in_view = !lv_obj_is_hidden(g_page) && !shell_modal();
    if (!in_view && ai_talk_state() != AiState::Off) ai_talk_stop();
    if (in_view) refresh();
}

}  // namespace

void ai_view_setup_show() { open_setup(); }
bool ai_view_setup_open() { return shell_modal() && shell_modal() == g_setup; }

void ai_view_begin() {
    g_page = shell_add_page(TAB_AI, Txt::Voice, on_knob, on_tap);
    lv_obj_set_clickable(g_page, true);
    g_status = make_text(g_page, &font_mono_20, 0, 246, 26, false);
    lv_obj_add_style(g_status, &theme_styles().row_selected, LV_STATE_CHECKED);
    g_heard = make_text(g_page, &font_mono_16, 26, 246, 48, true);
    g_box = lv_obj_create(g_page);
    lv_obj_set_size(g_box, 246, kBoxH);
    lv_obj_set_pos(g_box, 0, kBoxY);
    lv_obj_set_clickable(g_box, false);
    lv_obj_set_scroll_dir(g_box, LV_DIR_VER);
    lv_obj_add_style(g_box, &theme_styles().scrollbar, LV_PART_SCROLLBAR);
    g_said = make_text(g_box, &font_mono_16, 0, 236, 0, false);
    g_hint = make_text(g_page, &font_mono_16, 164, 200, 20, true);
    g_setup_key = lv_obj_create(g_page);
    lv_obj_set_size(g_setup_key, 150, 32);
    lv_obj_align(g_setup_key, LV_ALIGN_TOP_MID, 0, 156);
    lv_obj_set_scrollable(g_setup_key, false);
    lv_obj_set_clickable(g_setup_key, true);
    lv_obj_add_style(g_setup_key, &theme_styles().box, 0);
    lv_obj_set_style_pad_all(g_setup_key, 0, 0);
    lv_obj_t* l = lv_label_create(g_setup_key);
    lv_obj_set_style_text_font(l, &font_mono_16, 0);
    lv_label_set_text(l, "");
    lv_obj_center(l);

    g_setup = shell_add_modal();
    g_setup_title = make_text(g_setup, &font_mono_20, 18, 180, 26, false);
    g_setup_hint = make_text(g_setup, &font_mono_16, 46, 270, 22, true);
    g_qr = lv_qrcode_create(g_setup);
    lv_qrcode_set_size(g_qr, 148);
    lv_qrcode_set_quiet_zone(g_qr, true);
    lv_obj_align(g_qr, LV_ALIGN_TOP_MID, 0, 74);
    g_url = make_text(g_setup, &font_mono_20, 230, 300, 26, false);
    g_code = make_text(g_setup, &font_mono_28, 258, 280, 36, false);
    g_back = make_text(g_setup, &font_mono_16, 304, 200, 22, true);
    refresh();
    lv_timer_create(on_timer, 100, nullptr);
}
