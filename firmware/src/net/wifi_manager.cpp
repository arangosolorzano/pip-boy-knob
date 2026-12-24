#include "wifi_manager.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>

#include <atomic>
#include <mutex>

#include "config_files.h"
#include "config_parser.h"
#include "hal/storage.h"
#include "weather_client.h"

namespace {

constexpr uint32_t kConnectTimeoutMs = 10000;  // per network
constexpr uint32_t kRejectedPauseMs = 1000;    // between attempts if the network rejects the connection
constexpr uint32_t kRetryPauseMs = 10000;      // after all of them failed
constexpr time_t kValidTime = 1700000000;      // before this date the clock is not set

std::atomic<WifiState> g_state{WifiState::NoConfig};
std::atomic<bool> g_reload{false};
std::atomic<int> g_drop_reason{0};  // last disconnection reason (wifi_err_reason_t), 0 = none
std::mutex g_mutex;  // protects g_ssid
std::string g_ssid;
std::string g_tz, g_ntp;  // only the task touches these; SNTP keeps the pointer to g_ntp

void set_state(WifiState s, const std::string& ssid = "") {
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_ssid = ssid;
    }
    g_state = s;
}

// Sleeps for ms, but returns early if a reload is requested.
void nap(uint32_t ms) {
    for (uint32_t t0 = millis(); millis() - t0 < ms && !g_reload;) vTaskDelay(pdMS_TO_TICKS(100));
}

bool save_networks(const WifiConfig& c) {
    const std::string text = serialize_wifi_config(c, true);
    Preferences p;
    if (!p.begin("wifi", false)) return false;
    const bool ok = p.putString("networks", text.c_str()) == text.size();
    p.end();
    return ok;
}

WifiConfig load_networks() {
    WifiConfig c = parse_wifi_config(storage_read_text(kWifiFile, kConfigMaxBytes).c_str());
    if (!c.networks.empty()) {
        const bool saved = save_networks(c);
        Serial.printf("[wifi] %u networks in wifi.txt, nvs=%s\n", (unsigned)c.networks.size(), saved ? "OK" : "FAILED");
        // The original is only deleted if the networks are already safe in NVS and the copy without passwords was written.
        if (c.delete_after_import && saved &&
            storage_write_text(kWifiImportedFile, serialize_wifi_config(c, false).c_str())) {
            storage_remove(kWifiFile);
        }
        return c;
    }
    Preferences p;
    if (p.begin("wifi", true)) {
        c = parse_wifi_config(p.getString("networks", "").c_str());
        p.end();
    }
    Serial.printf("[wifi] %u networks in nvs\n", (unsigned)c.networks.size());
    return c;
}

void load_settings() {
    auto kv = parse_key_values(storage_read_text(kSettingsFile, kConfigMaxBytes).c_str());
    g_tz = kv["TIMEZONE"];
    if (!g_tz.empty()) {  // the clock is still set after a restart: the time zone cannot wait for Wi-Fi
        setenv("TZ", g_tz.c_str(), 1);
        tzset();
    }
    const std::string ntp = kv["NTP_SERVER"].empty() ? "pool.ntp.org" : kv["NTP_SERVER"];
    if (ntp != g_ntp) g_ntp = ntp;
    WeatherPlace place;
    if (parse_weather_place(kv["LAT"], kv["LON"], kv["CITY"], place)) weather_client_set_place(place);
}

bool try_network(const WifiNetwork& n) {
    WiFi.disconnect();
    vTaskDelay(pdMS_TO_TICKS(100));
    const auto start = [&n] {
        g_drop_reason = 0;
        WiFi.begin(n.ssid.c_str(), n.password.empty() ? nullptr : n.password.c_str());
    };
    start();
    for (uint32_t t0 = millis(); millis() - t0 < kConnectTimeoutMs && !g_reload;) {
        if (WiFi.status() == WL_CONNECTED) return true;
        // After an abrupt restart the router still thinks we are connected and may reject the first attempt.
        if (const int reason = g_drop_reason.exchange(0)) {
            Serial.printf("[wifi] rejected: %s\n", WiFi.disconnectReasonName(static_cast<wifi_err_reason_t>(reason)));
            vTaskDelay(pdMS_TO_TICKS(kRejectedPauseMs));
            start();
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    return false;
}

void wifi_task(void*) {
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) { g_drop_reason = info.wifi_sta_disconnected.reason; },
                 ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    WiFi.persistent(false);  // passwords are only stored in our own NVS namespace
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);  // this task decides when to reconnect, by priority
    WifiConfig config;
    g_reload = true;
    for (;;) {
        if (g_reload.exchange(false)) {
            WiFi.disconnect();
            load_settings();
            config = load_networks();
        }
        if (config.networks.empty()) {
            set_state(WifiState::NoConfig);
            nap(60000);
            continue;
        }
        if (g_state != WifiState::Offline) set_state(WifiState::Connecting);  // no flicker while retrying
        bool connected = false;
        for (size_t i = 0; i < config.networks.size() && !connected && !g_reload; ++i) {
            connected = try_network(config.networks[i]);
            Serial.printf("[wifi] network %u/%u: %s\n", (unsigned)i + 1, (unsigned)config.networks.size(),
                          connected ? "connected" : "no");
            if (connected) set_state(WifiState::Connected, config.networks[i].ssid);
        }
        if (!connected) {
            WiFi.disconnect();
            if (!g_reload) set_state(WifiState::Offline);
            nap(kRetryPauseMs);
            continue;
        }
        if (!g_tz.empty()) configTzTime(g_tz.c_str(), g_ntp.c_str());
        while (WiFi.status() == WL_CONNECTED && !g_reload) vTaskDelay(pdMS_TO_TICKS(500));
        Serial.println("[wifi] link lost or reload");
        set_state(WifiState::Connecting);
    }
}

}  // namespace

bool wifi_begin() { return xTaskCreatePinnedToCore(wifi_task, "wifi_mgr", 8192, nullptr, 1, nullptr, 0) == pdPASS; }
bool wifi_connected() { return g_state == WifiState::Connected; }
void wifi_reload() { g_reload = true; }
WifiState wifi_state() { return g_state; }

int wifi_rssi() { return wifi_connected() ? WiFi.RSSI() : 0; }

bool local_now(struct tm& t) {
    const time_t now = time(nullptr);
    if (now < kValidTime) return false;
    localtime_r(&now, &t);
    return true;
}
std::string clock_text() {
    struct tm t;
    if (!local_now(t)) return "";
    char buf[8];
    strftime(buf, sizeof(buf), "%H:%M", &t);
    return buf;
}
