#include "wifi_manager.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>

#include <atomic>
#include <mutex>

#include "app_link.h"
#include "config_files.h"
#include "config_parser.h"
#include "hal/storage.h"
#include "weather_client.h"

namespace {

constexpr uint32_t kConnectTimeoutMs = 10000;  // per network
constexpr uint32_t kJoinTimeoutMs = 20000;     // chosen by hand: our router has taken 9 s, rejections included
constexpr uint32_t kRejectedPauseMs = 1000;    // between attempts if the network rejects the connection
constexpr uint32_t kRetryPauseMs = 10000;      // after all of them failed
constexpr time_t kValidTime = 1700000000;      // before this date the clock is not set

std::atomic<WifiState> g_state{WifiState::NoConfig};
std::atomic<bool> g_reload{false};
std::atomic<int> g_drop_reason{0};  // last disconnection reason (wifi_err_reason_t), 0 = none
std::atomic<bool> g_scan{false}, g_join{false}, g_forget{false};  // requests from the interface
std::atomic<WifiJoin> g_join_state{WifiJoin::Idle};
std::mutex g_mutex;  // protects the ones below
std::string g_ssid, g_forget_ssid;
WifiNetwork g_wanted;
bool g_wanted_saved = false;  // use the stored password
std::vector<WifiFound> g_found;
std::vector<std::string> g_saved;
std::atomic<bool> g_has_tz{true};  // until the settings have been read, the phone's is not used
std::string g_tz, g_ntp;  // only the task touches these; SNTP keeps the pointer to g_ntp

void set_state(WifiState s, const std::string& ssid = "") {
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_ssid = ssid;
    }
    g_state = s;
}

bool asked() { return g_reload || g_scan || g_join || g_forget; }

// Sleeps for ms, but returns early if something is requested.
void nap(uint32_t ms) {
    for (uint32_t t0 = millis(); millis() - t0 < ms && !asked();) vTaskDelay(pdMS_TO_TICKS(100));
}

bool save_networks(const WifiConfig& c) {
    const std::string text = serialize_wifi_config(c, true);
    Preferences p;
    if (!p.begin("wifi", false)) return false;
    const bool ok = p.putString("networks", text.c_str()) == text.size();
    p.end();
    return ok;
}

void publish_saved(const WifiConfig& c) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_saved.clear();
    for (const WifiNetwork& n : c.networks) g_saved.push_back(n.ssid);
}

// Stores a change made on the knob. A wifi.txt left on the card wins at boot, so it has to say the same.
bool store_networks(const WifiConfig& c) {
    publish_saved(c);
    bool ok = save_networks(c);
    if (!parse_wifi_config(storage_read_text(kWifiFile, kConfigMaxBytes).c_str()).networks.empty()) {
        ok = storage_write_text(kWifiFile, serialize_wifi_config(c, true).c_str()) && ok;
    }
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
    g_has_tz = !g_tz.empty();
    if (g_has_tz) {  // the clock is still set after a restart: the time zone cannot wait for Wi-Fi
        setenv("TZ", g_tz.c_str(), 1);
        tzset();
    }
    const std::string ntp = kv["NTP_SERVER"].empty() ? "pool.ntp.org" : kv["NTP_SERVER"];
    if (ntp != g_ntp) g_ntp = ntp;
    WeatherPlace place;
    if (parse_weather_place(kv["LAT"], kv["LON"], kv["CITY"], place)) weather_client_set_place(place);
}

int g_last_reason = 0;  // of the last attempt; only the task touches it

bool try_network(const WifiNetwork& n, uint32_t timeout_ms) {
    WiFi.disconnect();
    vTaskDelay(pdMS_TO_TICKS(100));
    g_last_reason = 0;
    const auto start = [&n] {
        g_drop_reason = 0;
        WiFi.begin(n.ssid.c_str(), n.password.empty() ? nullptr : n.password.c_str());
    };
    start();
    for (uint32_t t0 = millis(); millis() - t0 < timeout_ms && !asked();) {
        if (WiFi.status() == WL_CONNECTED) return true;
        // After an abrupt restart the router still thinks we are connected and may reject the first attempt.
        if (const int reason = g_drop_reason.exchange(0)) {
            g_last_reason = reason;
            Serial.printf("[wifi] rejected: %s\n", WiFi.disconnectReasonName(static_cast<wifi_err_reason_t>(reason)));
            vTaskDelay(pdMS_TO_TICKS(kRejectedPauseMs));
            start();
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    return false;
}

void scan() {
    if (WiFi.status() != WL_CONNECTED) {  // it cannot scan while it is trying to connect
        WiFi.disconnect();
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    const int n = WiFi.scanNetworks();
    std::vector<WifiFound> found;
    for (int i = 0; i < n; ++i) {
        const wifi_auth_mode_t auth = WiFi.encryptionType(i);
        if (auth == WIFI_AUTH_WPA2_ENTERPRISE || auth == WIFI_AUTH_WPA3_ENTERPRISE) continue;  // these need a user name too
        found.push_back({WiFi.SSID(i).c_str(), static_cast<int>(WiFi.RSSI(i)), auth != WIFI_AUTH_OPEN});
    }
    WiFi.scanDelete();
    Serial.printf("[wifi] scan: %d\n", n);
    std::lock_guard<std::mutex> lock(g_mutex);
    g_found = found;
}

// Scan and forget: they do not need to drop the connection.
void attend(WifiConfig& config) {
    if (g_forget.exchange(false)) {
        std::unique_lock<std::mutex> lock(g_mutex);
        const std::string ssid = g_forget_ssid;
        const bool current = ssid == g_ssid;
        lock.unlock();
        if (wifi_remove(config, ssid)) Serial.printf("[wifi] forget %s\n", store_networks(config) ? "OK" : "FAILED");
        if (current) WiFi.disconnect();
    }
    if (g_scan) {
        scan();
        g_scan = false;
    }
}

// Tries the network chosen on the knob; true if it is connected.
bool join(WifiConfig& config) {
    std::unique_lock<std::mutex> lock(g_mutex);
    WifiNetwork n = g_wanted;
    g_wanted.password.assign(g_wanted.password.size(), '\0');
    const bool stored = g_wanted_saved;
    lock.unlock();
    g_join = false;
    if (stored) {
        for (const WifiNetwork& k : config.networks) {
            if (k.ssid == n.ssid) n.password = k.password;
        }
    }
    set_state(WifiState::Connecting);
    if (!try_network(n, kJoinTimeoutMs)) {
        const int r = g_last_reason;
        const bool password = r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                              r == WIFI_REASON_HANDSHAKE_TIMEOUT || r == WIFI_REASON_AUTH_EXPIRE || r == WIFI_REASON_MIC_FAILURE;
        Serial.printf("[wifi] join: no, reason=%d\n", r);
        g_join_state = password ? WifiJoin::BadPassword : r == WIFI_REASON_NO_AP_FOUND ? WifiJoin::NotFound : WifiJoin::Failed;
        return false;
    }
    const bool saved = wifi_add(config, n) && store_networks(config);
    Serial.printf("[wifi] join: connected, saved=%s\n", saved ? "OK" : "FAILED");
    set_state(WifiState::Connected, n.ssid);
    g_join_state = saved ? WifiJoin::Done : WifiJoin::NotSaved;
    return true;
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
            publish_saved(config);
        }
        attend(config);
        bool connected = g_join && join(config);
        if (!connected && config.networks.empty()) {
            set_state(WifiState::NoConfig);
            nap(60000);
            continue;
        }
        if (!connected && g_state != WifiState::Offline) set_state(WifiState::Connecting);  // no flicker while retrying
        for (size_t i = 0; i < config.networks.size() && !connected && !asked(); ++i) {
            connected = try_network(config.networks[i], kConnectTimeoutMs);
            Serial.printf("[wifi] network %u/%u: %s\n", (unsigned)i + 1, (unsigned)config.networks.size(),
                          connected ? "connected" : "no");
            if (connected) set_state(WifiState::Connected, config.networks[i].ssid);
        }
        if (!connected) {
            WiFi.disconnect();
            if (!asked()) set_state(WifiState::Offline);
            nap(kRetryPauseMs);
            continue;
        }
        if (!g_tz.empty()) configTzTime(g_tz.c_str(), g_ntp.c_str());
        while (WiFi.status() == WL_CONNECTED && !g_reload && !g_join) {
            attend(config);
            nap(500);
        }
        Serial.println("[wifi] link lost or reload");
        set_state(WifiState::Connecting);
    }
}

}  // namespace

bool wifi_begin() { return xTaskCreatePinnedToCore(wifi_task, "wifi_mgr", 8192, nullptr, 1, nullptr, 0) == pdPASS; }
bool wifi_connected() { return g_state == WifiState::Connected; }
void wifi_reload() { g_reload = true; }
WifiState wifi_state() { return g_state; }

void wifi_scan() { g_scan = true; }
bool wifi_scanning() { return g_scan; }
std::vector<WifiFound> wifi_found() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_found;
}
std::vector<std::string> wifi_saved() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_saved;
}
std::string wifi_current() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return wifi_connected() ? g_ssid : "";
}

static void ask_join(const WifiNetwork& network, bool saved) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_wanted = network;
    g_wanted_saved = saved;
    g_join_state = WifiJoin::Trying;
    g_join = true;
}
void wifi_join(const WifiNetwork& network) { ask_join(network, false); }
void wifi_join_saved(const std::string& ssid) { ask_join({ssid, "", 0}, true); }
WifiJoin wifi_join_state() { return g_join_state; }

void wifi_forget(const std::string& ssid) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_forget_ssid = ssid;
    g_forget = true;
}

int wifi_rssi() { return wifi_connected() ? WiFi.RSSI() : 0; }

bool local_now(struct tm& t) {
    const time_t now = time(nullptr);
    if (now < kValidTime) return false;
    localtime_r(&now, &t);
    return true;
}
void clock_from_phone(long long epoch, int seconds_east) {
    if (epoch < kValidTime || abs(seconds_east) > 15 * 3600) return;
    if (!g_has_tz) {
        setenv("TZ", app_time_zone(seconds_east).c_str(), 1);
        tzset();
    }
    // With a time zone and Wi-Fi, NTP keeps the clock.
    if (g_has_tz && wifi_connected() && time(nullptr) >= kValidTime) return;
    const timeval now = {static_cast<time_t>(epoch), 0};
    settimeofday(&now, nullptr);
}
std::string clock_text() {
    struct tm t;
    if (!local_now(t)) return "";
    char buf[8];
    strftime(buf, sizeof(buf), "%H:%M", &t);
    return buf;
}
