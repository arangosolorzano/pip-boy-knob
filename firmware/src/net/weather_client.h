#pragma once
#include "weather_report.h"

// Forecast from Open-Meteo over Wi-Fi, every 30 minutes, for the LAT, LON and CITY of settings.txt.
void weather_client_begin();
void weather_client_set_place(const WeatherPlace& place);  // asks again right away
bool weather_client_take(WeatherReport& out);  // true, and fills it in, if there is a new one. From any task.
