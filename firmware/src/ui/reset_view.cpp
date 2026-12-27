#include "reset_view.h"

#include <lvgl.h>

#include "hal/factory_reset.h"
#include "hal/haptics.h"
#include "health_view.h"
#include "shell.h"
#include "theme.h"

namespace {

lv_obj_t *g_page, *g_title, *g_body, *g_hold, *g_cancel;

lv_obj_t* make_text(const lv_font_t* font, int y) {
    lv_obj_t* l = lv_label_create(g_page);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(l, 270);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

lv_obj_t* make_key(int y, int w, int h) {
    lv_obj_t* key = lv_obj_create(g_page);
    lv_obj_set_size(key, w, h);
    lv_obj_align(key, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_scrollable(key, false);
    lv_obj_set_clickable(key, true);
    lv_obj_add_style(key, &theme_styles().box, 0);
    lv_obj_set_style_pad_all(key, 0, 0);
    lv_obj_t* l = lv_label_create(key);
    lv_obj_set_style_text_font(l, &font_mono_20, 0);
    lv_obj_center(l);
    return key;
}

void on_tap(lv_obj_t* obj) {
    if (obj == g_cancel) shell_close_modal();
}

void on_hold(lv_obj_t* obj) {
    if (obj != g_hold) {  // anywhere else, holding means back, as in the rest of the interface
        shell_close_modal();
        return;
    }
    haptics_alert();
    health_view_save();
    factory_reset_request();
}

void open() {
    lv_label_set_text_static(g_title, tr(Txt::Reset));
    lv_label_set_text_static(g_body, tr(Txt::ResetBody));
    lv_label_set_text_static(lv_obj_get_child(g_hold, 0), tr(Txt::HoldReset));
    lv_label_set_text_static(lv_obj_get_child(g_cancel, 0), tr(Txt::Cancel));
    shell_open_modal(g_page, nullptr, on_tap, on_hold);
}

}  // namespace

void reset_view_begin() {
    g_page = shell_add_modal();
    g_title = make_text(&font_mono_28, 36);
    g_body = make_text(&font_mono_16, 80);
    g_hold = make_key(176, 250, 56);
    g_cancel = make_key(246, 180, 44);
    shell_set_reset_tap_cb(open);
}
