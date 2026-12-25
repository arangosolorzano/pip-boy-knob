#include "computer_view.h"

#include <Arduino.h>
#include <lvgl.h>

#include "net/pc_link.h"
#include "shell.h"
#include "theme.h"

namespace {

constexpr uint32_t kPollMs = 200;
constexpr uint32_t kStaleMs = 5000;
enum Row { ROW_CPU, ROW_GPU, ROW_RAM, ROW_VRAM, ROW_NET, ROWS };
constexpr const char* kNames[ROWS] = {"CPU", "GPU", "RAM", "VRAM", ""};
constexpr int kRowStep = 38;

PcStats g_stats;
bool g_live = false;
lv_obj_t *g_data, *g_empty, *g_empty_hint, *g_value[ROWS], *g_bar[ROWS], *g_net;

lv_obj_t* text(lv_obj_t* parent, const lv_font_t* font, bool dim) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    if (dim) lv_obj_add_style(l, &theme_styles().dim, 0);
    lv_label_set_text(l, "");
    return l;
}

void set_text(lv_obj_t* l, const std::string& s) {
    if (s != lv_label_get_text(l)) lv_label_set_text(l, s.c_str());
}

void set_row(Row row, const std::string& value, int percent) {
    set_text(g_value[row], value);
    lv_bar_set_value(g_bar[row], percent < 0 ? 0 : percent, LV_ANIM_OFF);
}

void refresh() {
    lv_obj_set_hidden(g_data, !g_live);
    lv_obj_set_hidden(g_empty, g_live);
    lv_obj_set_hidden(g_empty_hint, g_live);
    set_text(g_empty, tr(Txt::NoComputer));
    set_text(g_empty_hint, tr(Txt::NoComputerHint));
    shell_set_sys(SYS_COMPUTER, g_live ? "OK" : "NO");
    if (!g_live) return;
    set_row(ROW_CPU, pc_load_text(g_stats.cpu, g_stats.cpu_temp), g_stats.cpu);
    set_row(ROW_GPU, pc_load_text(g_stats.gpu, g_stats.gpu_temp), g_stats.gpu);
    set_row(ROW_RAM, pc_memory_text(g_stats.ram_mb, g_stats.ram_total_mb), pc_percent(g_stats.ram_mb, g_stats.ram_total_mb));
    set_row(ROW_VRAM, pc_memory_text(g_stats.vram_mb, g_stats.vram_total_mb),
            pc_percent(g_stats.vram_mb, g_stats.vram_total_mb));
    set_text(g_net, std::string(tr(Txt::NetDown)) + " " + pc_rate_text(g_stats.down_kb) + "  " + tr(Txt::NetUp) + " " +
                        pc_rate_text(g_stats.up_kb));
}

void on_timer(lv_timer_t*) {
    static uint32_t last_ms = 0;
    static Lang lang = language();
    const bool fresh = pc_link_poll(g_stats);
    if (fresh) last_ms = millis();
    const bool live = fresh || (g_live && millis() - last_ms < kStaleMs);
    if (!fresh && live == g_live && lang == language()) return;
    if (live != g_live) Serial.printf("[pc] figures %s\n", live ? "arriving" : "stopped");
    g_live = live;
    lang = language();
    refresh();
}

}  // namespace

void computer_view_begin() {
    lv_obj_t* page = shell_add_page(TAB_STAT, Txt::Computer);
    g_data = lv_obj_create(page);
    lv_obj_set_size(g_data, lv_pct(100), lv_pct(100));
    lv_obj_set_scrollable(g_data, false);
    lv_obj_set_clickable(g_data, false);
    for (int i = 0; i < ROW_NET; ++i) {
        const int y = 2 + i * kRowStep;
        lv_obj_t* name = text(g_data, &font_mono_20, false);
        lv_label_set_text_static(name, kNames[i]);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 4, y);
        g_value[i] = text(g_data, &font_mono_20, false);
        lv_obj_align(g_value[i], LV_ALIGN_TOP_RIGHT, -4, y);
        g_bar[i] = lv_bar_create(g_data);
        lv_obj_set_size(g_bar[i], 246, 7);
        lv_obj_align(g_bar[i], LV_ALIGN_TOP_MID, 0, y + 26);
        lv_obj_add_style(g_bar[i], &theme_styles().slider_main, LV_PART_MAIN);
        lv_obj_add_style(g_bar[i], &theme_styles().slider_indicator, LV_PART_INDICATOR);
    }
    g_net = text(g_data, &font_mono_16, false);
    lv_obj_align(g_net, LV_ALIGN_TOP_MID, 0, 2 + ROW_NET * kRowStep);

    g_empty = text(page, &font_mono_20, false);
    lv_obj_align(g_empty, LV_ALIGN_CENTER, 0, -24);
    g_empty_hint = text(page, &font_mono_16, true);
    lv_obj_set_width(g_empty_hint, 230);
    lv_obj_set_style_text_align(g_empty_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_empty_hint, LV_ALIGN_CENTER, 0, 20);
    refresh();
    lv_timer_create(on_timer, kPollMs, nullptr);
}
