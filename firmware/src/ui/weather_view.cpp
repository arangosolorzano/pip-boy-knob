#include "weather_view.h"

#include <Arduino.h>
#include <lvgl.h>

#include "net/weather_client.h"
#include "net/wifi_manager.h"
#include "phone/chronos_link.h"
#include "shell.h"
#include "theme.h"

namespace {

constexpr int kForecastRows = 6;

PhoneWeather g_weather;
lv_obj_t *g_clock, *g_date, *g_temp, *g_condition, *g_city;
lv_obj_t *g_day[kForecastRows], *g_sky[kForecastRows], *g_range[kForecastRows];

lv_obj_t* text(lv_obj_t* parent, int y, const lv_font_t* font, bool dim) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    if (dim) lv_obj_add_style(l, &theme_styles().dim, 0);
    lv_label_set_text(l, "");
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

void set_text(lv_obj_t* l, const std::string& s) {
    if (s != lv_label_get_text(l)) lv_label_set_text(l, s.c_str());
}

void refresh() {
    struct tm t;
    const bool known = local_now(t);
    set_text(g_clock, known ? clock_text() : "--:--");
    set_text(g_date, known ? tr_item(Txt::Weekdays, t.tm_wday) + " " + std::to_string(t.tm_mday) + " " +
                                 tr_item(Txt::Months, t.tm_mon)
                           : "");

    // The first day is that of the last sync: if it has passed, today's is looked up.
    int first = 0;
    while (known && first < g_weather.count && g_weather.days[first].weekday != t.tm_wday) ++first;
    const bool any = first < g_weather.count;
    if (any) {
        const PhoneWeather::Day& d = g_weather.days[first];
        // The current temperature is only valid if the data is from today.
        set_text(g_temp, first == 0 ? std::to_string(d.temp) + "°" : std::to_string(d.high) + "°/" + std::to_string(d.low) + "°");
        // The phone says "sunny" at night too, and the last forecast may be from before sunset.
        const bool night = known && (t.tm_hour < 5 || t.tm_hour >= 20);
        set_text(g_condition, tr_item(Txt::Conditions, d.icon == 1 && night ? 8 : d.icon));
    } else {
        set_text(g_temp, "");
        set_text(g_condition, tr(Txt::NoWeather));
    }
    set_text(g_city, any ? g_weather.city : "");
    for (int i = 0; i < kForecastRows; ++i) {
        const int n = first + i;
        const bool ok = n < g_weather.count;
        const PhoneWeather::Day d = ok ? g_weather.days[n] : PhoneWeather::Day{};
        set_text(g_day[i], ok ? tr_item(Txt::Weekdays, d.weekday) : (i == 0 ? tr(Txt::NoWeather) : ""));
        set_text(g_sky[i], ok ? tr_item(Txt::Conditions, d.icon) : "");
        set_text(g_range[i], ok ? std::to_string(d.high) + "/" + std::to_string(d.low) + "°" : "");
    }
}

void on_timer(lv_timer_t*) {
    static bool from_wifi = false;  // it wins over the phone's: right place name and no app needed
    if (weather_client_take(g_weather)) from_wifi = true;
    WeatherReport phone;
    if (chronos_take_weather(phone) && !from_wifi) g_weather = phone;
    refresh();
}

}  // namespace

void weather_view_begin() {
    lv_obj_t* page = shell_add_page(TAB_WEATHER, Txt::Now);
    g_clock = text(page, 8, &font_clock_64, false);
    g_date = text(page, 78, &font_mono_20, true);
    g_temp = text(page, 106, &font_mono_28, false);
    g_condition = text(page, 140, &font_mono_20, false);
    g_city = text(page, 166, &font_mono_16, true);

    page = shell_add_page(TAB_WEATHER, Txt::Forecast);
    for (int i = 0; i < kForecastRows; ++i) {
        const int y = 6 + i * 31;
        g_day[i] = text(page, y, &font_mono_20, false);
        lv_obj_align(g_day[i], LV_ALIGN_TOP_LEFT, 2, y);
        g_sky[i] = text(page, y + 3, &font_mono_16, true);
        lv_obj_align(g_sky[i], LV_ALIGN_TOP_LEFT, 46, y + 3);
        g_range[i] = text(page, y, &font_mono_20, false);
        lv_obj_align(g_range[i], LV_ALIGN_TOP_RIGHT, -2, y);
    }
    refresh();
    lv_timer_create(on_timer, 1000, nullptr);
}
