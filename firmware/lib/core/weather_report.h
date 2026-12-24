#pragma once
#include <string>

// Forecast shown in WEATHER. It comes from Open-Meteo over Wi-Fi or, without it, from the phone.
struct WeatherReport {
    struct Day {
        int weekday, icon, temp, high, low;  // weekday: 0 = Sunday; icon: index into Txt::Conditions
    };
    int count = 0;
    Day days[7] = {};
    std::string city;
};

struct WeatherPlace {
    double lat = 0, lon = 0;
    std::string city;  // only shown on screen, never sent
};
bool parse_weather_place(const std::string& lat, const std::string& lon, const std::string& city, WeatherPlace& out);

// Request in CSV: easy to read without a JSON library. Coordinates are rounded to about 1 km for privacy.
std::string weather_url(const WeatherPlace& place);
bool parse_weather(const std::string& csv, WeatherReport& out);  // false, without touching out, if it is not valid
int weather_icon(int wmo_code, bool day = true);
