#include "shell.h"

#include <Arduino.h>

#include <string>
#include <vector>

#include "crt.h"
#include "hal/display.h"
#include "hal/knob.h"
#include "hal/leds.h"
#include "hal/touch.h"
#include "shell_nav.h"
#include "theme.h"
#include "ui_prefs.h"

namespace {

constexpr int kSize = 360;
constexpr int kMaxSubtabs = 8;
constexpr int kRowHeight = 32;
constexpr int kBrightnessMin = 5;  // never 0: a black screen would look switched off
constexpr int kBrightnessStep = 5;
constexpr int kCrtMax = 128;
constexpr int kCrtStep = 8;

constexpr Txt kTabNames[TAB_COUNT] = {Txt::TabStat, Txt::TabHealth, Txt::TabWeather,
                                       Txt::TabAlerts, Txt::TabMap, Txt::TabRadio, Txt::TabAi};

struct Page {
    Txt name = Txt::Sys;
    lv_obj_t* content = nullptr;
    int selected = 0;
    bool free = false;  // page without rows
    void (*knob)(int) = nullptr;
    void (*tap)(lv_obj_t*) = nullptr;
    void (*row_tap)(int) = nullptr;
    std::string title;  // instead of the name, if not empty
    bool title_active = false;
    void (*title_tap)() = nullptr;
};

ShellNav g_nav(TAB_COUNT);
int g_sys_subtab = 0;
void (*g_sys_tap_cb)(SysRow) = nullptr;
void (*g_status_tap_cb)() = nullptr;
void (*g_reset_tap_cb)() = nullptr;
constexpr int kStatusTapY = 296;  // the central area ends above it
Page g_pages[TAB_COUNT][kMaxSubtabs];

lv_obj_t* g_screen = nullptr;
lv_obj_t* g_arc = nullptr;
lv_obj_t* g_tabs_label = nullptr;
lv_obj_t* g_sub_label = nullptr;
lv_obj_t* g_status_label = nullptr;
lv_obj_t* g_toast = nullptr;
lv_obj_t* g_toast_title = nullptr;
lv_obj_t* g_toast_body = nullptr;
lv_timer_t* g_toast_timer = nullptr;
lv_obj_t* g_modal = nullptr;
void (*g_modal_knob)(int) = nullptr;
void (*g_modal_tap)(lv_obj_t*) = nullptr;
void (*g_modal_hold)(lv_obj_t*) = nullptr;
lv_point_t g_touch_point = {};

// --- Quick panel ---
enum PanelRow { PANEL_BRIGHTNESS, PANEL_CRT, PANEL_THEME, PANEL_LIGHTS, PANEL_LANGUAGE, PANEL_RESET, PANEL_ROWS };
lv_obj_t* g_panel = nullptr;
lv_obj_t* g_panel_row[PANEL_ROWS] = {};
lv_obj_t* g_panel_value[PANEL_ROWS] = {};
lv_obj_t* g_panel_slider[PANEL_ROWS] = {};
int g_panel_sel = PANEL_BRIGHTNESS;
int g_brightness = 100;
int g_crt = 64;

// Fixed labels that must be rewritten when the language changes.
struct TrLabel {
    lv_obj_t* label;
    Txt id;
};
std::vector<TrLabel> g_tr_labels;

void set_tr_text(lv_obj_t* label, Txt id) {
    lv_label_set_text_static(label, tr(id));
    g_tr_labels.push_back({label, id});
}

lv_obj_t* make_box(lv_obj_t* parent, int w, int h) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_size(o, w, h);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_clickable(o, false);
    return o;
}

// The LEDs lean towards blue: green and amber are purer here than on screen.
void apply_theme_colors() {
    display_set_noise_color(theme_colors().primary);
    leds_set_color(theme_current() == Theme::Green ? Rgb(0, 255, 20) : Rgb(255, 90, 0));
}

unsigned hex(lv_color_t c) { return lv_color_to_u32(c) & 0xFFFFFF; }

Page& page() { return g_pages[g_nav.tab()][g_nav.subtab()]; }

void refresh_header() {
    const ThemeColors& c = theme_colors();
    const int t = g_nav.tab();
    char buf[96];
    snprintf(buf, sizeof(buf), "#%06X %s  · ##%06X [ %s ]##%06X  ·  %s#", hex(c.mid),
             tr(kTabNames[(t + TAB_COUNT - 1) % TAB_COUNT]), hex(c.primary), tr(kTabNames[t]), hex(c.mid),
             tr(kTabNames[(t + 1) % TAB_COUNT]));
    lv_arclabel_set_text(g_tabs_label, buf);

    const bool lit = g_nav.mode() == KnobMode::SubTab || page().title_active;
    const int s = g_nav.subtab();
    // Arrows that do not apply are painted in the background colour: that keeps the name centred.
    const lv_color_t left = s > 0 ? c.mid : c.bg;
    const lv_color_t right = s < g_nav.subtab_count() - 1 ? c.mid : c.bg;
    snprintf(buf, sizeof(buf), "#%06X < ##%06X %s##%06X  >#", hex(left), hex(lit ? c.accent : c.primary),
             page().title.empty() ? tr(page().name) : page().title.c_str(), hex(right));
    lv_label_set_text(g_sub_label, buf);
    lv_obj_set_state(g_arc, LV_STATE_CHECKED, lit);
}

void show_page() {
    for (int t = 0; t < TAB_COUNT; ++t) {
        for (int s = 0; s < g_nav.subtab_count(t); ++s) {
            lv_obj_set_hidden(g_pages[t][s].content, t != g_nav.tab() || s != g_nav.subtab());
        }
    }
}

void select_row(Page& p, int index) {
    const int count = static_cast<int>(lv_obj_get_child_count(p.content));
    if (count == 0 || p.free) return;
    index = step_value(index, 0, 1, 0, count - 1);
    lv_obj_set_state(lv_obj_get_child(p.content, p.selected), LV_STATE_CHECKED, false);
    p.selected = index;
    lv_obj_t* row = lv_obj_get_child(p.content, index);
    lv_obj_set_state(row, LV_STATE_CHECKED, true);
    lv_obj_scroll_to_view(row, LV_ANIM_OFF);
}

// --- Quick panel ---
void refresh_panel() {
    lv_label_set_text_fmt(g_panel_value[PANEL_BRIGHTNESS], "%d%%", g_brightness);
    lv_label_set_text_fmt(g_panel_value[PANEL_CRT], "%d", g_crt);
    lv_label_set_text(g_panel_value[PANEL_THEME], theme_current() == Theme::Green ? tr(Txt::Green) : tr(Txt::Amber));
    static constexpr Txt lights[] = {Txt::LightsOff, Txt::LightsSolid, Txt::LightsPulse, Txt::LightsSweep};
    lv_label_set_text_static(g_panel_value[PANEL_LIGHTS], tr(lights[static_cast<int>(leds_mode())]));
    lv_label_set_text_static(g_panel_value[PANEL_LANGUAGE], tr(Txt::LanguageName));
    lv_slider_set_value(g_panel_slider[PANEL_BRIGHTNESS], g_brightness, LV_ANIM_OFF);
    lv_slider_set_value(g_panel_slider[PANEL_CRT], g_crt, LV_ANIM_OFF);
    for (int i = 0; i < PANEL_ROWS; ++i) lv_obj_set_state(g_panel_row[i], LV_STATE_CHECKED, i == g_panel_sel);
}

void set_brightness(int v) {
    g_brightness = v;
    display_set_brightness(static_cast<uint8_t>(v));
}

void set_crt(int v) {
    if (v == g_crt) return;
    g_crt = v;
    display_set_crt(static_cast<uint8_t>(v));
    lv_obj_invalidate(g_screen);  // scanlines are applied on flush: everything must be repainted
}

void toggle_theme() {
    theme_apply(theme_current() == Theme::Green ? Theme::Amber : Theme::Green);
    refresh_header();  // the arc colours are embedded in the text
    apply_theme_colors();
}

void cycle_lights(int steps) {
    const int n = static_cast<int>(LedMode::Count);
    leds_set_mode(static_cast<LedMode>(((static_cast<int>(leds_mode()) + steps) % n + n) % n));
}

void cycle_language(int steps) {
    const int n = static_cast<int>(Lang::Count);
    shell_set_language(static_cast<Lang>(((static_cast<int>(language()) + steps) % n + n) % n));
}

void on_slider(lv_event_t* e) {
    lv_obj_t* slider = static_cast<lv_obj_t*>(lv_event_get_target(e));
    const int v = lv_slider_get_value(slider);
    if (slider == g_panel_slider[PANEL_BRIGHTNESS]) {
        g_panel_sel = PANEL_BRIGHTNESS;
        set_brightness(v);
    } else {
        g_panel_sel = PANEL_CRT;
        set_crt(v);
    }
    refresh_panel();
}

void adjust_panel(int steps) {
    switch (g_panel_sel) {
        case PANEL_BRIGHTNESS: set_brightness(step_value(g_brightness, steps, kBrightnessStep, kBrightnessMin, 100)); break;
        case PANEL_CRT: set_crt(step_value(g_crt, steps, kCrtStep, 0, kCrtMax)); break;
        case PANEL_THEME: toggle_theme(); break;
        case PANEL_LIGHTS: cycle_lights(steps); break;
        case PANEL_LANGUAGE: cycle_language(steps); break;
        default: break;  // RESET only answers to a tap
    }
    refresh_panel();
}

void build_panel() {
    ThemeStyles& st = theme_styles();
    g_panel = make_box(g_screen, kSize, kSize);
    lv_obj_add_style(g_panel, &st.screen, 0);
    lv_obj_set_clickable(g_panel, true);  // blocks taps on the list below

    lv_obj_t* title = lv_label_create(g_panel);
    set_tr_text(title, Txt::Settings);
    lv_obj_set_style_text_font(title, &font_mono_28, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);

    static constexpr Txt names[PANEL_ROWS] = {Txt::Brightness, Txt::Crt, Txt::ThemeName, Txt::Lights, Txt::Language, Txt::Reset};
    static const int y[PANEL_ROWS] = {56, 107, 158, 190, 222, 254};
    for (int i = 0; i < PANEL_ROWS; ++i) {
        lv_obj_t* row = make_box(g_panel, 250, 32);
        lv_obj_add_style(row, &st.row, 0);
        lv_obj_add_style(row, &st.row_selected, LV_STATE_CHECKED);
        lv_obj_set_clickable(row, true);
        lv_obj_align(row, LV_ALIGN_TOP_MID, 0, y[i]);
        g_panel_row[i] = row;
        lv_obj_t* name = lv_label_create(row);
        set_tr_text(name, names[i]);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
        g_panel_value[i] = lv_label_create(row);
        lv_obj_align(g_panel_value[i], LV_ALIGN_RIGHT_MID, 0, 0);
        lv_label_set_text_static(g_panel_value[i], ">");  // RESET keeps it: it opens a page; the others get their value
        if (i != PANEL_BRIGHTNESS && i != PANEL_CRT) continue;

        lv_obj_t* sl = lv_slider_create(g_panel);
        lv_obj_set_size(sl, 220, 10);
        lv_obj_align(sl, LV_ALIGN_TOP_MID, 0, y[i] + 34);
        lv_obj_set_ext_click_area(sl, 10);
        lv_obj_add_style(sl, &st.slider_main, LV_PART_MAIN);
        lv_obj_add_style(sl, &st.slider_indicator, LV_PART_INDICATOR);
        lv_obj_add_style(sl, &st.slider_knob, LV_PART_KNOB);
        if (i == PANEL_BRIGHTNESS) lv_slider_set_range(sl, kBrightnessMin, 100);
        else lv_slider_set_range(sl, 0, kCrtMax);
        lv_obj_add_event_cb(sl, on_slider, LV_EVENT_VALUE_CHANGED, nullptr);
        g_panel_slider[i] = sl;
    }

    lv_obj_t* hint = lv_label_create(g_panel);
    set_tr_text(hint, Txt::HoldBack);
    lv_obj_set_style_text_font(hint, &font_mono_16, 0);
    lv_obj_add_style(hint, &st.dim, 0);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -44);
    lv_obj_set_hidden(g_panel, true);
}

// --- Construction ---
lv_obj_t* make_arclabel(int start, lv_arclabel_dir_t dir, const lv_font_t* font) {
    lv_obj_t* l = lv_arclabel_create(g_screen);
    lv_obj_set_size(l, kSize, kSize);
    lv_obj_center(l);
    lv_obj_set_clickable(l, false);
    lv_obj_set_style_text_font(l, font, 0);
    lv_arclabel_set_radius(l, 156);
    lv_arclabel_set_angle_start(l, start);
    lv_arclabel_set_angle_size(l, 140);
    lv_arclabel_set_dir(l, dir);
    lv_arclabel_set_text_horizontal_align(l, LV_ARCLABEL_TEXT_ALIGN_CENTER);
    return l;
}

void sweep_anim_cb(void* obj, int32_t y) { lv_obj_set_y(static_cast<lv_obj_t*>(obj), y); }

void start_sweep(lv_obj_t* bar) {
    static uint32_t rnd = esp_random() | 1;
    const CrtSweep sweep = crt_next_sweep(rnd);
    lv_obj_set_height(bar, sweep.height);
    lv_obj_set_y(bar, -sweep.height);  // out of sight during the pause
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, bar);
    lv_anim_set_exec_cb(&a, sweep_anim_cb);
    lv_anim_set_values(&a, -sweep.height, kSize);
    lv_anim_set_duration(&a, sweep.travel_ms);
    lv_anim_set_delay(&a, sweep.pause_ms);
    lv_anim_set_completed_cb(&a, [](lv_anim_t* done) { start_sweep(static_cast<lv_obj_t*>(done->var)); });
    lv_anim_start(&a);
}

void build_sweep() {
    lv_obj_t* bar = make_box(g_screen, kSize, 6);
    lv_obj_add_style(bar, &theme_styles().sweep, 0);
    start_sweep(bar);
}

void build_toast() {
    g_toast = make_box(g_screen, 270, 96);
    lv_obj_add_style(g_toast, &theme_styles().box, 0);
    lv_obj_center(g_toast);
    g_toast_title = lv_label_create(g_toast);
    lv_obj_align(g_toast_title, LV_ALIGN_TOP_LEFT, 0, 0);
    g_toast_body = lv_label_create(g_toast);
    lv_obj_set_style_text_font(g_toast_body, &font_mono_16, 0);
    lv_obj_set_width(g_toast_body, lv_pct(100));
    lv_label_set_long_mode(g_toast_body, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(g_toast_body, LV_ALIGN_TOP_LEFT, 0, 28);
    lv_obj_set_hidden(g_toast, true);
}

void hide_toast(lv_timer_t* t) {
    lv_obj_set_hidden(g_toast, true);
    lv_timer_pause(t);
}

struct Row {
    Txt name;
    const char* value;
};
template <size_t N>
void add_list(int tab, Txt name, const Row (&rows)[N]) {
    lv_obj_t* content = shell_subtab_content(tab, shell_add_subtab(tab, name));
    for (const Row& r : rows) {
        shell_add_row(content, "", r.value);
        lv_obj_t* row = lv_obj_get_child(content, -1);
        set_tr_text(lv_obj_get_child(row, 0), r.name);
    }
}

// Sample data (original); the real data will come from the SD card.
void build_example_pages() {
    // Board features and whether the firmware already uses them (shell_set_sys() updates them). Same order as SysRow.
    g_sys_subtab = g_nav.subtab_count(TAB_STAT);
    add_list(TAB_STAT, Txt::Sys,
             {{Txt::SysDisplay, "OK"}, {Txt::SysKnob, "OK"}, {Txt::SysHaptics, "OK"}, {Txt::SysSd, "-"},
              {Txt::SysWifi, "-"}, {Txt::SysBluetooth, "-"}, {Txt::TabAi, "-"}, {Txt::SysMic, "OK"},
              {Txt::SysAudio, "OK"}, {Txt::SysLights, "-"}, {Txt::Computer, "NO"}, {Txt::FindPhone, ">"}});
}

void apply_event(NavEvent ev) {
    switch (ev) {
        case NavEvent::TabChanged:
        case NavEvent::SubTabChanged:
            show_page();
            refresh_header();
            break;
        case NavEvent::ModeChanged: refresh_header(); break;
        case NavEvent::PanelOpened:
            g_panel_sel = PANEL_BRIGHTNESS;
            refresh_panel();
            refresh_header();
            lv_obj_set_hidden(g_panel, false);
            break;
        case NavEvent::PanelClosed:
            lv_obj_set_hidden(g_panel, true);
            ui_prefs_save(shell_prefs());
            break;
        case NavEvent::None: break;
    }
}

// A tap on a row selects it (in the list) or activates it (in the panel).
void tap_on(lv_obj_t* obj) {
    if (g_nav.panel_open()) {
        for (int i = 0; i < PANEL_ROWS; ++i) {
            if (obj != g_panel_row[i]) continue;
            g_panel_sel = i;
            if (i == PANEL_THEME) toggle_theme();
            if (i == PANEL_LIGHTS) cycle_lights(1);
            if (i == PANEL_LANGUAGE) cycle_language(1);
            if (i == PANEL_RESET && g_reset_tap_cb) g_reset_tap_cb();
            refresh_panel();
        }
        return;
    }
    Page& p = page();
    if (p.tap) p.tap(obj);
    if (p.free || lv_obj_get_parent(obj) != p.content) return;
    select_row(p, lv_obj_get_index(obj));
    if (p.row_tap) p.row_tap(p.selected);
    if (g_sys_tap_cb && g_nav.tab() == TAB_STAT && g_nav.subtab() == g_sys_subtab) {
        g_sys_tap_cb(static_cast<SysRow>(lv_obj_get_index(obj)));
    }
}

}  // namespace

void shell_begin() {
    const UiPrefs prefs = ui_prefs_load();
    set_language(prefs.lang);  // before creating any text
    g_brightness = prefs.brightness;
    g_crt = prefs.crt;
    theme_apply(prefs.theme);
    leds_set_mode(prefs.lights);
    apply_theme_colors();
    ThemeStyles& st = theme_styles();
    g_screen = lv_screen_active();
    lv_obj_add_style(g_screen, &st.screen, 0);
    lv_obj_set_scrollable(g_screen, false);

    g_arc = lv_arc_create(g_screen);
    lv_obj_set_size(g_arc, kSize - 4, kSize - 4);
    lv_obj_center(g_arc);
    lv_obj_set_clickable(g_arc, false);
    lv_arc_set_bg_angles(g_arc, 215, 325);
    lv_obj_add_style(g_arc, &st.arc, LV_PART_MAIN);
    lv_obj_add_style(g_arc, &st.arc_active, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_arc_width(g_arc, 0, LV_PART_INDICATOR);

    g_tabs_label = make_arclabel(200, LV_ARCLABEL_DIR_CLOCKWISE, &font_cond_20);
    lv_arclabel_set_recolor(g_tabs_label, true);
    static lv_font_t status_font = font_cond_20;  // the same one, with the Bluetooth and USB icons
    status_font.fallback = &font_icons_20;
    g_status_label = make_arclabel(20, LV_ARCLABEL_DIR_COUNTER_CLOCKWISE, &status_font);
    lv_obj_add_style(g_status_label, &st.dim, 0);

    g_sub_label = lv_label_create(g_screen);
    lv_label_set_recolor(g_sub_label, true);
    lv_obj_align(g_sub_label, LV_ALIGN_TOP_MID, 0, 62);

    build_example_pages();
    for (int t = 0; t < TAB_COUNT; ++t) {
        for (int s = 0; s < g_nav.subtab_count(t); ++s) select_row(g_pages[t][s], 0);
    }
    build_panel();
    build_toast();
    build_sweep();  // last: stays above everything

    set_brightness(g_brightness);
    display_set_crt(static_cast<uint8_t>(g_crt));
    show_page();
    refresh_header();
    refresh_panel();

    touch_set_gesture_cb(shell_on_gesture);
    knob_set_step_cb(shell_on_knob);
}

void shell_set_status(const char* left, const char* right) {
    char buf[64];
    snprintf(buf, sizeof(buf), right[0] ? "%s  ·  %s" : "%s", left, right);
    static char last[64] = "";
    if (strcmp(buf, last) == 0) return;  // no change, no repaint
    strcpy(last, buf);
    lv_arclabel_set_text(g_status_label, buf);
}

void shell_toast(const char* title, const char* body, uint32_t ms) {
    lv_label_set_text(g_toast_title, title);
    lv_label_set_text(g_toast_body, body);
    lv_obj_set_hidden(g_toast, false);
    if (!g_toast_timer) g_toast_timer = lv_timer_create(hide_toast, ms, nullptr);
    lv_timer_set_period(g_toast_timer, ms);
    lv_timer_reset(g_toast_timer);
    lv_timer_resume(g_toast_timer);
}

UiPrefs shell_prefs() { return {theme_current(), g_brightness, g_crt, leds_mode(), language()}; }

void shell_set_prefs(const UiPrefs& p) {
    if (p.theme != theme_current()) toggle_theme();
    set_brightness(step_value(p.brightness, 0, 1, kBrightnessMin, 100));
    set_crt(step_value(p.crt, 0, 1, 0, kCrtMax));
    leds_set_mode(p.lights);
    if (p.lang != language()) shell_set_language(p.lang);
    refresh_panel();
    ui_prefs_save(shell_prefs());
}

void shell_set_language(Lang l) {
    set_language(l);
    for (const TrLabel& t : g_tr_labels) lv_label_set_text_static(t.label, tr(t.id));
    refresh_header();
    refresh_panel();
}

void shell_go_to(int tab, int subtab) {
    if (g_nav.panel_open()) apply_event(g_nav.on_gesture(Gesture::LongPress, 0, 0, false));  // closes it
    apply_event(g_nav.go_to(tab, subtab));
}

lv_obj_t* shell_add_modal() {
    lv_obj_t* m = make_box(g_screen, kSize, kSize);
    lv_obj_add_style(m, &theme_styles().screen, 0);
    lv_obj_set_clickable(m, true);
    lv_obj_set_hidden(m, true);
    lv_obj_move_to_index(m, lv_obj_get_index(g_toast));  // above the panel, below the notices
    return m;
}

void shell_open_modal(lv_obj_t* modal, void (*knob)(int), void (*tap)(lv_obj_t*), void (*hold)(lv_obj_t*)) {
    shell_close_modal();
    g_modal = modal;
    g_modal_knob = knob;
    g_modal_tap = tap;
    g_modal_hold = hold;
    lv_obj_set_hidden(modal, false);
}

void shell_close_modal() {
    if (g_modal) lv_obj_set_hidden(g_modal, true);
    g_modal = nullptr;
}

lv_obj_t* shell_modal() { return g_modal; }
lv_point_t shell_touch_point() { return g_touch_point; }

void shell_hide_toast() {
    if (g_toast_timer) hide_toast(g_toast_timer);
}

int shell_add_subtab(int tab, Txt name) {
    if (tab < 0 || tab >= TAB_COUNT || g_nav.subtab_count(tab) >= kMaxSubtabs) return -1;
    const int s = g_nav.add_subtab(tab);
    lv_obj_t* c = lv_obj_create(g_screen);
    lv_obj_set_size(c, 254, kRowHeight * 6 + 4);
    lv_obj_align(c, LV_ALIGN_CENTER, 0, 12);
    lv_obj_add_style(c, &theme_styles().frame, 0);
    lv_obj_add_style(c, &theme_styles().scrollbar, LV_PART_SCROLLBAR);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(c, LV_DIR_VER);
    lv_obj_set_hidden(c, true);
    // Pages added after the panel go below it: otherwise they cover it and take its taps.
    if (g_panel) lv_obj_move_to_index(c, lv_obj_get_index(g_panel));
    g_pages[tab][s].name = name;
    g_pages[tab][s].content = c;
    return s;
}

lv_obj_t* shell_subtab_content(int tab, int s) {
    if (tab < 0 || tab >= TAB_COUNT || s < 0 || s >= g_nav.subtab_count(tab)) return nullptr;
    return g_pages[tab][s].content;
}

lv_obj_t* shell_tab_content(int tab) {
    if (tab < 0 || tab >= TAB_COUNT) return nullptr;
    return shell_subtab_content(tab, g_nav.subtab(tab));
}

lv_obj_t* shell_add_page(int tab, Txt name, void (*knob)(int), void (*tap)(lv_obj_t*)) {
    const int s = shell_add_subtab(tab, name);
    if (s < 0) return nullptr;
    Page& p = g_pages[tab][s];
    p.free = true;
    p.knob = knob;
    p.tap = tap;
    lv_obj_set_layout(p.content, LV_LAYOUT_NONE);
    lv_obj_set_scrollable(p.content, false);
    return p.content;
}

void shell_add_row(lv_obj_t* content, const char* name, const char* value) {
    if (!content) return;
    lv_obj_t* row = make_box(content, lv_pct(100), kRowHeight);
    lv_obj_add_style(row, &theme_styles().row, 0);
    lv_obj_add_style(row, &theme_styles().row_selected, LV_STATE_CHECKED);
    lv_obj_set_clickable(row, true);
    lv_obj_t* n = lv_label_create(row);
    lv_label_set_text(n, name);
    lv_obj_align(n, LV_ALIGN_LEFT_MID, 0, 0);
    if (value[0]) {
        lv_obj_t* v = lv_label_create(row);
        lv_label_set_text(v, value);
        lv_obj_align(v, LV_ALIGN_RIGHT_MID, 0, 0);
    }
    if (lv_obj_get_child_count(content) == 1) lv_obj_set_state(row, LV_STATE_CHECKED, true);  // the first one, selected
}

void shell_set_sys(SysRow row, const char* value) {
    lv_obj_t* v = lv_obj_get_child(lv_obj_get_child(shell_subtab_content(TAB_STAT, g_sys_subtab), row), 1);
    if (strcmp(lv_label_get_text(v), value) != 0) lv_label_set_text(v, value);
}

void shell_clear_rows(int tab, int s) {
    lv_obj_t* c = shell_subtab_content(tab, s);
    if (!c) return;
    lv_obj_clean(c);
    g_pages[tab][s].selected = 0;
}

void shell_set_row_tap_cb(int tab, int s, void (*cb)(int)) {
    if (shell_subtab_content(tab, s)) g_pages[tab][s].row_tap = cb;
}

void shell_set_title_tap_cb(int tab, int s, void (*tap)()) {
    if (shell_subtab_content(tab, s)) g_pages[tab][s].title_tap = tap;
}

void shell_set_title(int tab, int s, const char* text, bool active) {
    if (!shell_subtab_content(tab, s)) return;
    Page& p = g_pages[tab][s];
    if (p.title == text && p.title_active == active) return;
    p.title = text;
    p.title_active = active;
    if (&p == &page()) refresh_header();
}

void shell_set_sys_tap_cb(void (*cb)(SysRow)) { g_sys_tap_cb = cb; }
void shell_set_reset_tap_cb(void (*cb)()) { g_reset_tap_cb = cb; }
void shell_set_status_tap_cb(void (*cb)()) { g_status_tap_cb = cb; }

void shell_on_gesture(Gesture g, int x0, int y0) {
    if (g == Gesture::None) return;
    lv_point_t pt = g_touch_point = {x0, y0};
    lv_obj_t* hit = lv_indev_search_obj(g_screen, &pt);
    if (g_modal) {
        if (g == Gesture::Tap && hit && g_modal_tap) g_modal_tap(hit);
        if (g == Gesture::LongPress && hit && g_modal_hold) g_modal_hold(hit);
        return;
    }
    if (g == Gesture::Tap && y0 >= kStatusTapY && !g_nav.panel_open()) {
        if (g_status_tap_cb) g_status_tap_cb();
        return;
    }
    if (g == Gesture::Tap && y0 < ShellNav::kTopArcY && !g_nav.panel_open() && page().title_tap) {
        page().title_tap();
        return;
    }
    const bool on_control = hit && lv_obj_check_type(hit, &lv_slider_class);
    const NavEvent ev = g_nav.on_gesture(g, x0, y0, on_control);
    apply_event(ev);
    if (g == Gesture::Tap && ev == NavEvent::None && hit && !on_control) tap_on(hit);
}

void shell_on_knob(int steps) {
    if (g_modal) {
        if (g_modal_knob) g_modal_knob(steps);
        return;
    }
    switch (g_nav.mode()) {
        case KnobMode::List:
            if (page().knob) page().knob(steps);
            else select_row(page(), page().selected + steps);
            break;
        case KnobMode::SubTab: apply_event(g_nav.on_knob(steps)); break;
        case KnobMode::Panel: adjust_panel(steps); break;
    }
}
