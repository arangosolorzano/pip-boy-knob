#include "theme.h"

namespace {

Theme g_theme = Theme::Green;
ThemeColors g_colors;
ThemeStyles g_styles;
bool g_ready = false;

ThemeColors make_colors(Theme t) {
    if (t == Theme::Amber) {
        return {lv_color_hex(0xFF9F1C), lv_color_hex(0xC47612), lv_color_hex(0x5C3608), lv_color_hex(0x1F1002),
                lv_color_hex(0xFF9F1C)};
    }
    return {lv_color_hex(0x1ED788), lv_color_hex(0x18AD6D), lv_color_hex(0x0C5936), lv_color_hex(0x001100),
            lv_color_hex(0xFF9F1C)};
}

void init_styles() {
    ThemeStyles& s = g_styles;
    lv_style_t* all[] = {&s.screen, &s.dim, &s.frame, &s.row, &s.row_selected, &s.arc, &s.arc_active, &s.scrollbar,
                         &s.slider_main, &s.slider_indicator, &s.slider_knob, &s.box, &s.sweep, &s.reading};
    for (lv_style_t* st : all) lv_style_init(st);

    lv_style_set_bg_opa(&s.screen, LV_OPA_COVER);
    lv_style_set_text_font(&s.screen, &font_mono_20);

    lv_style_set_border_width(&s.frame, 2);
    lv_style_set_border_side(&s.frame, (lv_border_side_t)(LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_BOTTOM));

    lv_style_set_bg_opa(&s.row, LV_OPA_TRANSP);
    lv_style_set_pad_hor(&s.row, 8);
    lv_style_set_bg_opa(&s.row_selected, LV_OPA_COVER);

    lv_style_set_arc_width(&s.arc, 4);
    lv_style_set_arc_rounded(&s.arc, true);

    lv_style_set_bg_opa(&s.scrollbar, LV_OPA_COVER);
    lv_style_set_width(&s.scrollbar, 3);

    lv_style_set_bg_opa(&s.slider_main, LV_OPA_COVER);
    lv_style_set_bg_opa(&s.slider_indicator, LV_OPA_COVER);
    lv_style_set_bg_opa(&s.slider_knob, LV_OPA_COVER);
    lv_style_set_pad_all(&s.slider_knob, 5);

    lv_style_set_bg_opa(&s.box, LV_OPA_COVER);
    lv_style_set_border_width(&s.box, 2);
    lv_style_set_pad_all(&s.box, 10);

    lv_style_set_bg_opa(&s.sweep, LV_OPA_30);
}

}  // namespace

void theme_apply(Theme t) {
    if (!g_ready) {
        init_styles();
        g_ready = true;
    }
    g_theme = t;
    g_colors = make_colors(t);
    const ThemeColors& c = g_colors;
    ThemeStyles& s = g_styles;
    lv_style_set_bg_color(&s.screen, c.bg);
    lv_style_set_text_color(&s.screen, c.primary);
    lv_style_set_text_color(&s.dim, c.mid);
    lv_style_set_border_color(&s.frame, c.dark);
    lv_style_set_text_color(&s.row, c.primary);
    lv_style_set_bg_color(&s.row_selected, c.accent);
    lv_style_set_text_color(&s.row_selected, c.bg);
    lv_style_set_arc_color(&s.arc, c.dark);
    lv_style_set_arc_color(&s.arc_active, c.accent);
    lv_style_set_bg_color(&s.scrollbar, c.mid);
    lv_style_set_bg_color(&s.slider_main, c.dark);
    lv_style_set_bg_color(&s.slider_indicator, c.primary);
    lv_style_set_bg_color(&s.slider_knob, c.accent);
    lv_style_set_bg_color(&s.box, c.bg);
    lv_style_set_border_color(&s.box, c.primary);
    lv_style_set_bg_color(&s.sweep, c.primary);
    lv_style_set_border_color(&s.reading, c.accent);
    lv_obj_report_style_change(nullptr);
}

Theme theme_current() { return g_theme; }
const ThemeColors& theme_colors() { return g_colors; }
ThemeStyles& theme_styles() { return g_styles; }
