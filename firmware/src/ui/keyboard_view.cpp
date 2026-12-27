#include "keyboard_view.h"

#include <lvgl.h>

#include <algorithm>

#include "hal/haptics.h"
#include "hal/touch.h"
#include "keyboard.h"
#include "shell.h"
#include "status_line.h"
#include "theme.h"

namespace {

constexpr int kTextY = 50, kTextW = 240;
constexpr uint32_t kFlashMs = 150;

Keyboard g_kb;
lv_obj_t *g_page, *g_title, *g_text, *g_keys;
lv_timer_t* g_flash_timer;
int g_flash = -1;  // key just pressed
bool g_secret = false, g_mask = false;
void (*g_done)(bool, const std::string&) = nullptr;

void draw_text(lv_layer_t* layer, const lv_area_t& box, const char* s, const lv_font_t* font, lv_color_t color,
               lv_text_align_t align = LV_TEXT_ALIGN_CENTER) {
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = s;
    d.text_local = 1;
    d.font = font;
    d.color = color;
    d.align = align;
    lv_area_t a = box;
    a.y1 += (lv_area_get_height(&box) - lv_font_get_line_height(font)) / 2;
    lv_draw_label(layer, &d, &a);
}

lv_area_t key_area(int i) {
    const KeyBox& b = Keyboard::key(i);
    return {b.x + 1, b.y + 1, b.x + b.w - 2, b.y + b.h - 2};
}

void draw_keys(lv_event_t* e) {
    lv_layer_t* layer = lv_event_get_layer(e);
    const ThemeColors& c = theme_colors();
    const lv_area_t clip = layer->_clip_area;
    for (int i = 0; i < Keyboard::kKeys; ++i) {
        const lv_area_t a = key_area(i);
        if (a.y2 < clip.y1 || a.y1 > clip.y2 || a.x2 < clip.x1 || a.x1 > clip.x2) continue;
        const KeyKind kind = Keyboard::key(i).kind;
        const bool on = (i == g_flash && !g_mask) || (kind == KeyKind::Shift && g_kb.shifted());
        lv_draw_rect_dsc_t r;
        lv_draw_rect_dsc_init(&r);
        r.bg_opa = on ? LV_OPA_COVER : LV_OPA_TRANSP;
        r.bg_color = c.accent;
        r.border_width = 1;
        r.border_color = kind == KeyKind::Ok ? c.primary : c.dark;
        lv_draw_rect(layer, &r, &a);
        const lv_color_t color = on ? c.bg : c.primary;
        const char one[2] = {g_kb.character(i), 0};
        switch (kind) {
            case KeyKind::Char: draw_text(layer, a, one, &font_mono_20, color); break;
            case KeyKind::Shift:
                if (g_kb.letters()) draw_text(layer, a, g_kb.locked() ? ICON_SHIFT_LOCK : ICON_SHIFT, &font_icons_20, color);
                else draw_text(layer, a, g_kb.page() == 1 ? "[\\]" : "123", &font_mono_16, color);
                break;
            case KeyKind::Delete: draw_text(layer, a, ICON_DELETE, &font_icons_20, color); break;
            case KeyKind::Page: draw_text(layer, a, g_kb.letters() ? "123#" : "abc", &font_mono_16, color); break;
            case KeyKind::Space: draw_text(layer, a, tr(Txt::Space), &font_mono_16, color); break;
            case KeyKind::Back: draw_text(layer, a, tr(Txt::Back), &font_mono_16, color); break;
            case KeyKind::Ok: draw_text(layer, a, "OK", &font_mono_20, color); break;
            case KeyKind::None: break;
        }
    }
}

void draw_line(lv_event_t* e) {
    lv_layer_t* layer = lv_event_get_layer(e);
    const ThemeColors& c = theme_colors();
    lv_area_t a;
    lv_obj_get_coords(g_text, &a);
    const int col_w = lv_font_get_glyph_width(&font_mono_20, '0', '0');
    size_t cursor = 0;
    std::string s = g_kb.visible((kTextW - 4) / col_w, cursor);
    if (g_secret && g_mask) std::fill(s.begin(), s.end(), '*');
    draw_text(layer, a, s.c_str(), &font_mono_20, c.primary, LV_TEXT_ALIGN_LEFT);
    std::fill(s.begin(), s.end(), '\0');
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_color = c.accent;
    const int x = a.x1 + static_cast<int>(cursor) * col_w;
    const lv_area_t bar = {x, a.y1 + 4, x + 1, a.y2 - 5};
    lv_draw_rect(layer, &r, &bar);
}

void repaint_key(int i) {
    if (i < 0) return;
    const lv_area_t a = key_area(i);
    lv_obj_invalidate_area(g_keys, &a);
}

void end_flash(lv_timer_t* t) {
    const int was = g_flash;
    g_flash = -1;
    repaint_key(was);
    lv_timer_pause(t);
}

void finish(bool ok) {
    std::string text = ok ? g_kb.text() : "";
    g_kb.clear();
    touch_set_private(false);
    g_done(ok, text);
    std::fill(text.begin(), text.end(), 0);
}

void on_touch(lv_obj_t*) {
    const lv_point_t p = shell_touch_point();
    const int i = Keyboard::key_at(p.x, p.y);
    if (i < 0) return;
    haptics_tick();
    const int page = g_kb.page();
    const bool shifted = g_kb.shifted(), locked = g_kb.locked();
    const KeyKind kind = g_kb.press(i);
    if (kind == KeyKind::Ok || kind == KeyKind::Back) {
        finish(kind == KeyKind::Ok);
        return;
    }
    repaint_key(g_flash);
    g_flash = i;
    lv_timer_reset(g_flash_timer);
    lv_timer_resume(g_flash_timer);
    if (page != g_kb.page() || shifted != g_kb.shifted() || locked != g_kb.locked()) lv_obj_invalidate(g_keys);
    else repaint_key(i);
    lv_obj_invalidate(g_text);
}

void on_knob(int steps) {
    g_kb.move(steps);
    lv_obj_invalidate(g_text);
}

lv_obj_t* make_canvas(int y, int w, int h, lv_event_cb_t draw) {
    lv_obj_t* o = lv_obj_create(g_page);
    lv_obj_set_size(o, w, h);
    lv_obj_align(o, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_clickable(o, false);
    lv_obj_add_event_cb(o, draw, LV_EVENT_DRAW_MAIN, nullptr);
    return o;
}

}  // namespace

void keyboard_view_open(const char* title, const std::string& text, size_t max, bool secret,
                        void (*done)(bool, const std::string&)) {
    g_done = done;
    g_secret = secret;
    g_flash = -1;
    g_kb.open(text, max);
    touch_set_private(secret);
    lv_label_set_text(g_title, title);
    lv_obj_invalidate(g_page);
    shell_open_modal(g_page, on_knob, on_touch, on_touch);  // a slow press also types
}

bool keyboard_view_active() { return g_page && shell_modal() == g_page; }
void keyboard_view_mask(bool on) { g_mask = on; }

void keyboard_view_begin() {
    g_page = shell_add_modal();
    g_title = lv_label_create(g_page);
    lv_obj_set_style_text_font(g_title, &font_mono_16, 0);
    lv_obj_add_style(g_title, &theme_styles().dim, 0);
    lv_obj_set_style_text_align(g_title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_size(g_title, 170, 20);
    lv_label_set_long_mode(g_title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_align(g_title, LV_ALIGN_TOP_MID, 0, 24);
    g_text = make_canvas(kTextY, kTextW, 34, draw_line);
    lv_obj_add_style(g_text, &theme_styles().frame, 0);
    lv_obj_set_style_border_side(g_text, LV_BORDER_SIDE_BOTTOM, 0);
    g_keys = make_canvas(Keyboard::kTop, 360, 360 - Keyboard::kTop, draw_keys);
    g_flash_timer = lv_timer_create(end_flash, kFlashMs, nullptr);
    lv_timer_pause(g_flash_timer);
}
