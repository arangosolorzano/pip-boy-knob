#include "ai_view.h"

#include <Arduino.h>
#include <lvgl.h>

#include "ai_panes.h"
#include "debug_remote.h"
#include "hal/haptics.h"
#include "net/ai_setup_page.h"
#include "net/ai_talk.h"
#include "net/radio_player.h"
#include "net/wifi_manager.h"
#include "shell.h"
#include "theme.h"

namespace {

constexpr int kWidth = 254, kHeight = 196;  // the whole page: its lines give way to the boxes
constexpr int kBorder = 2, kPadX = 5, kPadY = 1;
constexpr uint32_t kVolumeMs = 1500;

struct Pane {
    lv_obj_t *box, *text;
};
lv_obj_t* g_page;
Pane g_question, g_answer;
lv_obj_t* g_sides[2];  // arcs beside the page: a tap there takes the knob to the volume
AiPart g_chosen = AiPart::None;   // with a tap
AiPart g_reading = AiPart::None;  // what the knob moves now
constexpr int kSubtab = 0;
lv_obj_t *g_setup, *g_setup_title, *g_setup_hint, *g_qr, *g_url, *g_code, *g_back;
uint32_t g_volume_ms = 0;  // until when the title shows the volume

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

int line_height() { return lv_font_get_line_height(&font_mono_16); }
bool resting() { return ai_talk_state() == AiState::Off || ai_talk_state() == AiState::Waiting; }
bool fits(const Pane& p) {
    return !lv_label_get_text(p.text)[0] || lv_obj_get_height(p.text) <= lv_obj_get_content_height(p.box);
}

void scroll(const Pane& p, int y) {
    if (y != lv_obj_get_scroll_y(p.box)) lv_obj_scroll_to_y(p.box, y, LV_ANIM_OFF);
}

void refresh_title(AiState state) {
    char text[32];
    if (!ai_talk_has_key()) {
        snprintf(text, sizeof(text), "%s", tr(Txt::SetUp));
    } else if (static_cast<int32_t>(g_volume_ms - millis()) > 0) {
        snprintf(text, sizeof(text), "VOL %d", radio_volume());
    } else {
        snprintf(text, sizeof(text), "%s", tr(state == AiState::Connecting  ? Txt::AiConnecting
                                              : state == AiState::Listening ? Txt::AiListening
                                              : state == AiState::Speaking  ? Txt::AiSpeaking
                                                                            : Txt::TapTalk));
    }
    shell_set_title(TAB_AI, kSubtab, text, state == AiState::Listening);
}

void refresh() {
    const AiState state = ai_talk_state();
    const bool off = state == AiState::Off;
    refresh_title(state);
    static uint32_t exchange = 0;
    if (exchange != ai_talk_exchange()) {
        exchange = ai_talk_exchange();
        g_chosen = AiPart::None;
        scroll(g_question, 0);
        scroll(g_answer, 0);
    }
    std::string heard, said;
    ai_talk_text(heard, said);
    const char* problem = !off ? "" : ai_talk_has_key() ? error_text(ai_talk_error()) : tr(Txt::AiNoKey);
    set_text(g_question.text, problem[0] ? problem : heard);
    set_text(g_answer.text, said);
    lv_obj_update_layout(g_page);

    g_reading = ai_knob(g_chosen, resting(), fits(g_question), fits(g_answer));
    const int question = lv_label_get_text(g_question.text)[0] ? lv_obj_get_height(g_question.text) : 0;
    const AiPanes panes = ai_panes(kHeight, line_height(), 2 * (kBorder + kPadY), question, g_reading == AiPart::Question);
    lv_obj_set_hidden(g_question.box, question == 0);
    lv_obj_set_height(g_question.box, panes.question);
    lv_obj_set_height(g_answer.box, panes.answer);
    lv_obj_set_y(g_answer.box, panes.answer_y);
    for (lv_obj_t* side : g_sides) lv_obj_set_state(side, LV_STATE_CHECKED, g_reading == AiPart::Volume);
    lv_obj_set_state(g_question.box, LV_STATE_CHECKED, g_reading == AiPart::Question);
    lv_obj_set_state(g_answer.box, LV_STATE_CHECKED, g_reading == AiPart::Answer);
    if (state == AiState::Speaking && g_reading != AiPart::Answer) {  // the text follows the voice
        scroll(g_answer, ai_follow(ai_talk_progress(), lv_obj_get_height(g_answer.text),
                                     lv_obj_get_content_height(g_answer.box)));
    }
}

void on_title_tap() {
    haptics_tick();
    if (!ai_talk_has_key()) {
        open_setup();
    } else if (resting() && debug_remote_acting()) {
        Serial.println("[remote] microphone not opened: only a finger can");
    } else {
        if (resting()) g_chosen = AiPart::None;
        ai_talk_tap();
    }
}

void on_tap(lv_obj_t* obj) {
    lv_area_t page;
    lv_obj_get_coords(g_page, &page);
    const int x = shell_touch_point().x;
    const AiPart part = x < page.x1 || x > page.x2 ? AiPart::Volume
                        : obj == g_question.box    ? AiPart::Question
                        : obj == g_answer.box      ? AiPart::Answer
                                                   : AiPart::None;
    if (part == AiPart::None) return;
    haptics_tick();
    g_chosen = ai_tap(g_chosen, part);
    if (g_chosen == AiPart::Volume) g_volume_ms = millis() + kVolumeMs;
    if (g_chosen != AiPart::Question) scroll(g_question, 0);  // closed, it shows its first lines
    refresh();
}

void on_knob(int steps) {
    if (g_reading == AiPart::Question || g_reading == AiPart::Answer) {
        const Pane& p = g_reading == AiPart::Question ? g_question : g_answer;
        scroll(p, ai_scroll(lv_obj_get_scroll_y(p.box), steps, line_height(), lv_obj_get_height(p.text),
                            lv_obj_get_content_height(p.box)));
    } else {
        radio_set_volume(radio_volume() + steps);
        g_volume_ms = millis() + kVolumeMs;
    }
    refresh();
}

lv_obj_t* make_side(int from, int to) {
    lv_obj_t* arc = lv_arc_create(lv_obj_get_parent(g_page));
    lv_obj_set_size(arc, 356, 356);  // same circle as the top arc
    lv_obj_center(arc);
    lv_obj_set_clickable(arc, false);
    lv_arc_set_bg_angles(arc, from, to);
    lv_obj_add_style(arc, &theme_styles().arc, LV_PART_MAIN);
    lv_obj_add_style(arc, &theme_styles().arc_active, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_arc_width(arc, 0, LV_PART_INDICATOR);
    lv_obj_move_to_index(arc, lv_obj_get_index(g_page));  // below the panel and the full screens
    return arc;
}

Pane make_pane(bool dim) {
    Pane p;
    p.box = lv_obj_create(g_page);
    lv_obj_set_width(p.box, kWidth);
    lv_obj_set_pos(p.box, 0, 0);
    lv_obj_set_clickable(p.box, true);
    lv_obj_set_scroll_dir(p.box, LV_DIR_VER);
    lv_obj_add_style(p.box, &theme_styles().frame, 0);
    lv_obj_add_style(p.box, &theme_styles().reading, LV_STATE_CHECKED);
    lv_obj_set_style_border_side(p.box, LV_BORDER_SIDE_FULL, 0);
    lv_obj_set_style_pad_hor(p.box, kPadX, 0);
    lv_obj_set_style_pad_ver(p.box, kPadY, 0);
    lv_obj_add_style(p.box, &theme_styles().scrollbar, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(p.box, kBorder, LV_PART_SCROLLBAR);  // inside the box, not over its line
    lv_obj_set_style_pad_ver(p.box, kBorder, LV_PART_SCROLLBAR);
    p.text = lv_label_create(p.box);
    lv_obj_set_style_text_font(p.text, &font_mono_16, 0);
    if (dim) lv_obj_add_style(p.text, &theme_styles().dim, 0);
    lv_obj_set_width(p.text, kWidth - 2 * (kBorder + kPadX));
    lv_label_set_text(p.text, "");
    return p;
}

void on_timer(lv_timer_t*) {
    if (ai_view_setup_open()) poll_setup();
    const bool in_view = !lv_obj_is_hidden(g_page) && !shell_modal();
    if (!in_view && ai_talk_state() != AiState::Off) ai_talk_stop();
    for (lv_obj_t* side : g_sides) lv_obj_set_hidden(side, lv_obj_is_hidden(g_page));
    if (in_view) refresh();
}

}  // namespace

void ai_view_setup_show() { open_setup(); }
bool ai_view_setup_open() { return shell_modal() && shell_modal() == g_setup; }

void ai_view_begin() {
    g_page = shell_add_page(TAB_AI, Txt::Voice, on_knob, on_tap);
    shell_set_title_tap_cb(TAB_AI, kSubtab, on_title_tap);
    lv_obj_set_style_border_width(g_page, 0, 0);
    lv_obj_set_style_pad_all(g_page, 0, 0);
    g_sides[0] = make_side(152, 208);
    g_sides[1] = make_side(332, 28);
    g_question = make_pane(true);
    g_answer = make_pane(false);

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
