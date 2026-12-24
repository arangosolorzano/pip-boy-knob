#include "weather_report.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace {

bool to_number(const std::string& s, double limit, double& out) {
    char* end = nullptr;
    out = strtod(s.c_str(), &end);
    return end != s.c_str() && *end == 0 && fabs(out) <= limit;
}

int weekday(int y, int m, int d) {  // Sakamoto; 0 = Sunday
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) --y;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

}  // namespace

bool parse_weather_place(const std::string& lat, const std::string& lon, const std::string& city, WeatherPlace& out) {
    WeatherPlace p;
    if (!to_number(lat, 90, p.lat) || !to_number(lon, 180, p.lon)) return false;
    p.city = city;
    out = p;
    return true;
}

std::string weather_url(const WeatherPlace& place) {
    char buf[300];
    snprintf(buf, sizeof(buf),
             "http://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,is_day"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=7&format=csv",
             place.lat, place.lon);
    return buf;
}

int weather_icon(int code, bool day) {
    if (code <= 1) return day ? 1 : 8;                            // sunny : clear
    if (code == 2) return 0;                                      // partly cloudy
    if (code == 3) return 4;                                      // cloudy
    if (code < 50) return 7;                                      // fog
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) return 2;  // snow
    return code >= 95 ? 5 : 3;                                    // storm : rain
}

bool parse_weather(const std::string& csv, WeatherReport& out) {
    WeatherReport w;
    int now_code = -1, is_day = 1;
    float now_temp = 0;
    for (size_t pos = 0; pos < csv.size() && w.count < 7;) {
        size_t end = csv.find('\n', pos);
        if (end == std::string::npos) end = csv.size();
        const std::string line = csv.substr(pos, end - pos);
        pos = end + 1;
        int y, m, d, hh, mm, code;
        float high, low;
        if (sscanf(line.c_str(), "%4d-%2d-%2dT%2d:%2d,%f,%d,%d", &y, &m, &d, &hh, &mm, &now_temp, &code, &is_day) == 8) {
            now_code = code;
        } else if (sscanf(line.c_str(), "%4d-%2d-%2d,%d,%f,%f", &y, &m, &d, &code, &high, &low) == 6 && m >= 1 && m <= 12) {
            w.days[w.count++] = {weekday(y, m, d), weather_icon(code), static_cast<int>(lroundf(high)),
                                 static_cast<int>(lroundf(high)), static_cast<int>(lroundf(low))};
        }
    }
    if (!w.count || now_code < 0) return false;
    w.days[0].temp = static_cast<int>(lroundf(now_temp));
    w.days[0].icon = weather_icon(now_code, is_day != 0);
    w.city = out.city;
    out = w;
    return true;
}
