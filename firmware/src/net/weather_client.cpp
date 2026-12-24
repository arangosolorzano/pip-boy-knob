#include "weather_client.h"

#include <Arduino.h>
#include <HTTPClient.h>

#include <atomic>
#include <mutex>

#include "wifi_manager.h"

namespace {

constexpr uint32_t kRefreshMs = 30 * 60 * 1000;
constexpr uint32_t kRetryMs = 60 * 1000;
constexpr uint32_t kStack = 8192;

std::mutex g_mutex;  // protects the ones below
WeatherPlace g_place;
WeatherReport g_report;
bool g_has_place = false, g_new = false;
std::atomic<bool> g_ask{false};

// Plain HTTP on purpose: TLS needs over 32 KB of internal memory, which is not there. The location goes rounded.
bool fetch(const WeatherPlace& place) {
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(8000);
    if (!http.begin(weather_url(place).c_str())) return false;
    const int status = http.GET();
    WeatherReport w;
    w.city = place.city;
    const bool ok = status == HTTP_CODE_OK && parse_weather(http.getString().c_str(), w);
    http.end();
    Serial.printf("[weather] http=%d days=%d\n", status, ok ? w.count : 0);
    if (!ok) return false;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_report = w;
    g_new = true;
    return true;
}

void weather_task(void*) {
    uint32_t last = 0, wait = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        std::unique_lock<std::mutex> lock(g_mutex);
        const bool has_place = g_has_place;
        const WeatherPlace place = g_place;
        lock.unlock();
        if (!has_place || !wifi_connected()) continue;
        if (!g_ask.exchange(false) && millis() - last < wait) continue;
        wait = fetch(place) ? kRefreshMs : kRetryMs;
        last = millis();
    }
}

}  // namespace

// Its stack goes to PSRAM: internal memory is scarce and this task never writes to flash.
void weather_client_begin() {
    if (xTaskCreatePinnedToCoreWithCaps(weather_task, "weather", kStack, nullptr, 1, nullptr, 0, MALLOC_CAP_SPIRAM) != pdPASS) {
        Serial.println("[weather] task FAILED");
    }
}

void weather_client_set_place(const WeatherPlace& place) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_place = place;
    g_has_place = true;
    g_ask = true;
}

bool weather_client_take(WeatherReport& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_new) return false;
    g_new = false;
    out = g_report;
    return true;
}
