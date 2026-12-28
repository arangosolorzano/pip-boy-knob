#pragma once
#include <lvgl.h>

enum class Theme { Green, Amber };

struct ThemeColors {
    lv_color_t primary;  // active text and borders
    lv_color_t mid;      // secondary text
    lv_color_t dark;     // frames and fills
    lv_color_t bg;       // background
    lv_color_t accent;   // knob selection: amber in both themes
};

// Shared styles: changing the theme recolours them here and the whole UI updates by itself.
struct ThemeStyles {
    lv_style_t screen, dim, frame, row, row_selected, arc, arc_active, scrollbar;
    lv_style_t slider_main, slider_indicator, slider_knob, box, sweep, reading;  // reading: border of the text the knob scrolls
};

void theme_apply(Theme t);  // the first call creates the styles; only from the LVGL task (or before starting it)
Theme theme_current();
const ThemeColors& theme_colors();
ThemeStyles& theme_styles();
