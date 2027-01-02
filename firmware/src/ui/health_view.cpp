#include "health_view.h"

#include <Arduino.h>
#include <Preferences.h>
#include <lvgl.h>

#include <algorithm>

#include "hal/haptics.h"
#include "health_log.h"
#include "net/steps_client.h"
#include "net/wifi_manager.h"
#include "phone/chronos_link.h"
#include "shell.h"
#include "theme.h"

namespace {

constexpr Txt kNames[HEALTH_ITEMS] = {Txt::Water, Txt::Coffee, Txt::Beer, Txt::Steps};
constexpr int kRowH = 46;
constexpr int kBarMaxH = 70;
constexpr int kBarBase = 124;           // and of the base of the bars
constexpr uint32_t kSaveDelayMs = 3000;  // saved once the user stops touching it, to spare the flash

HealthLog g_log;
int g_day = 0;  // today; 0 while the time is unknown
bool g_dirty = false;
uint32_t g_version = 0;  // of what is shown
uint32_t g_changed_ms = 0;
int g_sel = HEALTH_WATER;  // drink the knob changes
int g_chart = HEALTH_WATER;

lv_obj_t *g_row[HEALTH_ITEMS], *g_name[HEALTH_ITEMS], *g_value[HEALTH_ITEMS];
lv_obj_t *g_minus[HEALTH_ITEMS], *g_plus[HEALTH_ITEMS];
constexpr int kBodyRows = 4;
constexpr Txt kBodyNames[kBodyRows] = {Txt::Distance, Txt::Energy, Txt::Heart, Txt::Sleep};
HealthToday g_body;              // from our Android app
bool g_phone_steps = false;      // it also brings the steps: then Google's are not used
lv_obj_t *g_body_name[kBodyRows], *g_body_value[kBodyRows], *g_body_hint;

lv_obj_t *g_title, *g_avg, *g_prev, *g_bar[7], *g_bar_value[7], *g_bar_day[7];

int today() {
    struct tm t;
    return local_now(t) ? day_number(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) : 0;
}

lv_obj_t* text(lv_obj_t* parent, const lv_font_t* font, bool dim) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    if (dim) lv_obj_add_style(l, &theme_styles().dim, 0);
    lv_label_set_text(l, "");
    return l;
}

void refresh_body() {
    const bool today = g_day != 0 && g_body.day == g_day;
    char s[kBodyRows][24] = {"--", "--", "--", "--"};
    if (today && g_body.metres >= 0) snprintf(s[0], sizeof(s[0]), "%d.%d KM", g_body.metres / 1000, g_body.metres % 1000 / 100);
    if (today && g_body.kcal >= 0) snprintf(s[1], sizeof(s[1]), "%d KCAL", g_body.kcal);
    if (today && g_body.heart > 0) snprintf(s[2], sizeof(s[2]), "%d BPM", g_body.heart);
    if (today && g_body.sleep_min >= 0) snprintf(s[3], sizeof(s[3]), "%d:%02d H", g_body.sleep_min / 60, g_body.sleep_min % 60);
    for (int i = 0; i < kBodyRows; ++i) {
        lv_label_set_text_static(g_body_name[i], tr(kBodyNames[i]));
        lv_label_set_text(g_body_value[i], s[i]);
    }
    lv_label_set_text_static(g_body_hint, today ? "" : tr(Txt::BodyHint));
}

void refresh() {
    ++g_version;
    refresh_body();
    for (int i = 0; i < HEALTH_ITEMS; ++i) {
        const HealthItem item = static_cast<HealthItem>(i);
        const int v = g_log.get(g_day, item);
        lv_label_set_text_static(g_name[i], tr(kNames[i]));
        // Without data from Google Health, no false zero is shown.
        const StepsState source = steps_client_state();
        const bool sign_in = item == HEALTH_STEPS && !g_phone_steps && source == StepsState::Refused;
        const bool set_up = item == HEALTH_STEPS && !g_phone_steps && source == StepsState::NoAccount && v == 0;
        if (item == HEALTH_STEPS) lv_obj_set_style_text_font(g_value[i], sign_in || set_up ? &font_mono_20 : &font_mono_28, 0);
        if (sign_in || set_up) lv_label_set_text_static(g_value[i], tr(sign_in ? Txt::SignIn : Txt::SetUp));
        else if (g_day == 0 || (item == HEALTH_STEPS && v == 0)) lv_label_set_text_static(g_value[i], "--");
        else lv_label_set_text_fmt(g_value[i], "%d", v);
        lv_obj_set_state(g_row[i], LV_STATE_CHECKED, i == g_sel);
    }

    const HealthItem item = static_cast<HealthItem>(g_chart);
    const int total = g_log.week_total(g_day, item);
    lv_label_set_text_static(g_title, tr(kNames[g_chart]));
    char buf[48], avg[24];
    if (item == HEALTH_STEPS) snprintf(avg, sizeof(avg), tr(Txt::PerDay), total / 7);
    else snprintf(avg, sizeof(avg), tr(Txt::WeekAverage), total / 7, total % 7 * 10 / 7);
    snprintf(buf, sizeof(buf), tr(Txt::WeekTotal), total);
    lv_label_set_text_fmt(g_avg, "%s   %s", buf, avg);
    snprintf(buf, sizeof(buf), tr(Txt::PrevWeek), g_log.week_total(g_day - 7, item));
    lv_label_set_text(g_prev, buf);
    int max = 1;
    for (int i = 0; i < 7; ++i) max = std::max(max, g_log.get(g_day - 6 + i, item));
    for (int i = 0; i < 7; ++i) {
        const int day = g_day - 6 + i;
        const int v = g_log.get(day, item);
        const int h = 2 + v * (kBarMaxH - 2) / max;
        lv_obj_set_size(g_bar[i], 24, h);
        lv_obj_set_y(g_bar[i], kBarBase - h);
        if (v >= 1000) lv_label_set_text_fmt(g_bar_value[i], "%dk", (v + 500) / 1000);
        else if (v) lv_label_set_text_fmt(g_bar_value[i], "%d", v);
        else lv_label_set_text_static(g_bar_value[i], "");
        lv_obj_align_to(g_bar_value[i], g_bar[i], LV_ALIGN_OUT_TOP_MID, 0, 0);
        lv_label_set_text(g_bar_day[i], g_day ? tr_item(Txt::WeekLetters, weekday(day)).c_str() : "");
    }
}

void change(int item, int delta) {
    if (g_day == 0) {
        shell_toast(tr(Txt::NoClock), tr(Txt::NoClockHint), 3000);
        return;
    }
    g_log.add(g_day, static_cast<HealthItem>(item), delta);
    g_dirty = true;
    g_changed_ms = millis();
    refresh();
}

void take_steps() {
    static StepsState shown = StepsState::NoAccount;
    const StepsState state = steps_client_state();
    std::vector<DaySteps> days;
    PhoneHealth phone;
    const bool from_phone = chronos_take_health(phone);
    if (!steps_client_take(days) && state == shown && !from_phone) return;
    shown = state;
    if (from_phone) {
        g_body = phone.today;
        g_phone_steps = g_phone_steps || !phone.steps.empty();
    }
    if (g_phone_steps) days = phone.steps;
    for (const DaySteps& d : days) {
        if (g_log.get(d.day, HEALTH_STEPS) == d.steps) continue;
        g_log.set(d.day, HEALTH_STEPS, d.steps);
        g_dirty = true;
        g_changed_ms = millis();
    }
    refresh();
}

void on_today_knob(int steps) { change(g_sel, steps); }  // the phone also changes them, without moving the selection

void on_today_tap(lv_obj_t* obj) {
    if (obj == g_row[HEALTH_STEPS]) {
        haptics_tick();
        if (g_phone_steps) {
            shell_toast(tr(Txt::Steps), tr(Txt::StepsPhone), 3000);
            return;
        }
        const bool ready = steps_client_state() == StepsState::Ready;
        if (ready) steps_client_refresh();
        shell_toast(tr(Txt::Steps), tr(!ready ? Txt::StepsSetUp : wifi_connected() ? Txt::StepsAsk : Txt::NoWifi), 3000);
        return;
    }
    for (int i = 0; i < HEALTH_STEPS; ++i) {
        if (obj == g_plus[i] || obj == g_minus[i]) {
            haptics_tick();
            g_sel = i;
            change(i, obj == g_plus[i] ? 1 : -1);
        } else if (obj == g_row[i]) {
            g_sel = i;
            refresh();
        }
    }
}

void on_week_knob(int steps) {
    g_chart = ((g_chart + steps) % HEALTH_ITEMS + HEALTH_ITEMS) % HEALTH_ITEMS;
    refresh();
}

void on_timer(lv_timer_t*) {
    take_steps();
    static Lang lang = language();
    const int day = today();
    if (day != g_day || lang != language()) {  // day change, time just known, or language
        g_day = day;
        lang = language();
        refresh();
    }
    if (millis() - g_changed_ms >= kSaveDelayMs) health_view_save();
}

lv_obj_t* make_key(lv_obj_t* row, int x, const char* symbol) {
    lv_obj_t* key = lv_obj_create(row);
    lv_obj_set_size(key, 44, 36);
    lv_obj_align(key, LV_ALIGN_LEFT_MID, x, 0);
    lv_obj_set_scrollable(key, false);
    lv_obj_set_clickable(key, true);
    lv_obj_add_style(key, &theme_styles().box, 0);
    lv_obj_set_style_pad_all(key, 0, 0);
    lv_obj_t* l = text(key, &font_mono_28, false);
    lv_obj_add_style(l, &theme_styles().screen, 0);  // on the selected row the inherited text is dark
    lv_obj_set_style_bg_opa(l, LV_OPA_TRANSP, 0);  // otherwise it covers part of the frame
    lv_label_set_text_static(l, symbol);
    lv_obj_center(l);
    return key;
}

}  // namespace

void health_view_add(HealthItem item, int delta) { change(item, delta); }
uint32_t health_view_changes() { return g_version; }
std::string health_view_week() { return g_day ? g_log.week_text(g_day) : ""; }

void health_view_save() {
    if (!g_dirty) return;
    g_dirty = false;
    Preferences p;
    const std::string s = g_log.serialize();
    const bool ok = p.begin("health", false) && p.putString("log", s.c_str()) == s.size();
    p.end();
    Serial.printf("[health] saved %u bytes %s\n", (unsigned)s.size(), ok ? "OK" : "FAILED");
    if (!ok) shell_toast(tr(Txt::Failure), "HEALTH", 3000);
}

void health_view_begin() {
    Preferences p;
    if (p.begin("health", true)) {
        g_log.parse(p.getString("log", "").c_str());
        p.end();
    }
    g_day = today();

    lv_obj_t* page = shell_add_page(TAB_HEALTH, Txt::Today, on_today_knob, on_today_tap);
    for (int i = 0; i < HEALTH_ITEMS; ++i) {
        lv_obj_t* row = lv_obj_create(page);
        lv_obj_set_size(row, lv_pct(100), kRowH);
        lv_obj_set_pos(row, 0, i * (kRowH + 1));
        lv_obj_set_scrollable(row, false);
        lv_obj_set_clickable(row, true);
        lv_obj_add_style(row, &theme_styles().row, 0);
        lv_obj_add_style(row, &theme_styles().row_selected, LV_STATE_CHECKED);
        g_row[i] = row;
        g_name[i] = text(row, &font_mono_20, false);
        lv_obj_align(g_name[i], LV_ALIGN_LEFT_MID, 0, 0);
        g_value[i] = text(row, &font_mono_28, false);
        if (i == HEALTH_STEPS) {
            lv_obj_align(g_value[i], LV_ALIGN_RIGHT_MID, 0, 0);
            continue;
        }
        g_minus[i] = make_key(row, 98, "-");
        g_plus[i] = make_key(row, 192, "+");
        lv_obj_set_width(g_value[i], 48);
        lv_obj_set_style_text_align(g_value[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(g_value[i], LV_ALIGN_LEFT_MID, 143, 0);
    }

    page = shell_add_page(TAB_HEALTH, Txt::Week, on_week_knob);
    g_title = text(page, &font_mono_20, false);
    lv_obj_align(g_title, LV_ALIGN_TOP_MID, 0, 4);
    for (int i = 0; i < 7; ++i) {
        g_bar[i] = lv_obj_create(page);
        lv_obj_add_style(g_bar[i], &theme_styles().slider_indicator, 0);
        lv_obj_set_clickable(g_bar[i], false);
        lv_obj_set_x(g_bar[i], 6 + i * 35);
        g_bar_value[i] = text(page, &font_mono_16, false);
        g_bar_day[i] = text(page, &font_mono_16, true);
        lv_obj_set_pos(g_bar_day[i], 13 + i * 35, kBarBase + 1);
    }
    g_avg = text(page, &font_mono_16, false);
    lv_obj_align(g_avg, LV_ALIGN_TOP_MID, 0, 146);
    g_prev = text(page, &font_mono_16, true);
    lv_obj_align(g_prev, LV_ALIGN_TOP_MID, 0, 165);

    page = shell_add_page(TAB_HEALTH, Txt::Body);
    for (int i = 0; i < kBodyRows; ++i) {
        g_body_name[i] = text(page, &font_mono_20, false);
        lv_obj_align(g_body_name[i], LV_ALIGN_TOP_LEFT, 4, 12 + i * 38);
        g_body_value[i] = text(page, &font_mono_20, false);
        lv_obj_align(g_body_value[i], LV_ALIGN_TOP_RIGHT, -4, 12 + i * 38);
    }
    g_body_hint = text(page, &font_mono_16, true);
    lv_obj_set_width(g_body_hint, 240);
    lv_obj_set_style_text_align(g_body_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_body_hint, LV_ALIGN_TOP_MID, 0, 163);

    refresh();
    lv_timer_create(on_timer, 500, nullptr);
}
