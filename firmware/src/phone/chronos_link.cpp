#include "chronos_link.h"

#include <Arduino.h>
#include <ChronosESP32.h>
#include <esp_random.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <mutex>

#include "phone_text.h"

namespace {

ChronosESP32* g_watch = nullptr;
std::atomic<bool> g_connected{false};
std::atomic<int> g_battery{100};
std::atomic<bool> g_charging{false};

// The library reports from the NimBLE task: data is copied here and the UI picks it up from its own task.
std::mutex g_mutex;
std::deque<PhoneAlert> g_alerts;  // queue: several can arrive in a row
PhoneMusic g_music;
PhoneNav g_nav;
PhoneWeather g_weather;
bool g_music_new = false, g_nav_new = false, g_weather_new = false;
std::atomic<MediaKey> g_key{MediaKey::None};
std::atomic<int> g_volume{0};
uint32_t g_code = kNoPairCode;
bool g_code_new = false;

std::string clean(const String& s, int max_chars) { return clean_text(s.c_str(), max_chars); }

void on_connection(bool connected) {
    g_connected = connected;
    Serial.printf("[phone] %s\n", connected ? "connected" : "disconnected");
    if (connected) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_music = PhoneMusic();
    g_nav = PhoneNav();
    g_music_new = g_nav_new = true;
}

void set_alert(const String& app, const String& title, const String& text, bool call) {
    PhoneAlert a;
    a.app = clean(app, 18);
    a.title = clean(title, 24);
    a.text = a.title;
    const std::string body = clean(text, 60);
    if (!a.text.empty() && !body.empty()) a.text += ": ";
    a.text += body;
    a.call = call;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_alerts.push_back(a);
    if (g_alerts.size() > 10) g_alerts.pop_front();
}

void on_notification(Notification n) {
    Serial.printf("[phone] notification icon=%d title=%u chars text=%u chars\n", n.icon, n.title.length(),
                  n.message.length());
    set_alert(n.app, n.title, n.message, false);
}

void on_ringer(String caller, bool ringing) {
    Serial.printf("[phone] call %s\n", ringing ? "ringing" : "ended");
    if (ringing) set_alert("", caller, "", true);
}

void copy_music() {
    const MusicInfo& m = g_watch->getMusicInfo();
    Serial.printf("[phone] music state=%u title=%u artist=%u app=%u chars\n", m.state, m.title.length(),
                  m.artist.length(), m.appName.length());
    std::lock_guard<std::mutex> lock(g_mutex);
    g_music = {clean(m.title, 60), clean(m.artist, 38), clean(m.appName, 24), m.state == 1};
    g_music_new = true;
}

void copy_nav() {
    const Navigation& n = g_watch->getNavigation();
    Serial.printf("[phone] nav active=%d nav=%d icon=%d title=%u dir=%u eta=%u dist=%u dur=%u chars\n", n.active,
                  n.isNavigation, n.hasIcon, n.title.length(), n.directions.length(), n.eta.length(),
                  n.distance.length(), n.duration.length());
    std::lock_guard<std::mutex> lock(g_mutex);
    g_nav.active = n.active;
    g_nav.has_icon = n.hasIcon;
    g_nav.title = clean(n.title, 16);
    g_nav.directions = clean(n.directions, 70);
    g_nav.eta = clean(n.eta, 24);
    g_nav.distance = clean(n.distance, 12);
    g_nav.duration = clean(n.duration, 14);
    memcpy(g_nav.icon, n.icon, sizeof(g_nav.icon));
    g_nav_new = true;
}

void copy_weather() {
    PhoneWeather w;
    // The library never initialises its counter: until the first forecast arrives it holds garbage.
    const int count = g_watch->getWeatherCount();
    w.count = count >= 0 && count <= CS_WEATHER_SIZE ? std::min(count, 7) : 0;
    for (int i = 0; i < w.count; ++i) {
        const Weather& d = g_watch->getWeatherAt(i);
        w.days[i] = {d.day, d.icon, d.temp, d.high, d.low};
    }
    w.city = clean(g_watch->getWeatherCity(), 20);
    Serial.printf("[phone] weather days=%d city=%u chars\n", w.count, (unsigned)w.city.size());
    std::lock_guard<std::mutex> lock(g_mutex);
    g_weather = w;
    g_weather_new = true;
}

void on_config(Config config, uint32_t a, uint32_t) {
    if (config == CF_MUSIC) copy_music();
    if (config == CF_WEATHER) copy_weather();
    if (config == CF_NAV_DATA || (config == CF_NAV_ICON && a == 2)) copy_nav();  // the icon arrives in 3 chunks
}

void show_code(uint32_t code) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_code = code;
    g_code_new = true;
}

// The library accepts anyone. This filter sits in front: it does not pass on the connection, the subscription or
// any data until the phone is paired with the code.
class Guard : public NimBLEServerCallbacks, public NimBLECharacteristicCallbacks {
public:
    void install() {
        server_ = NimBLEDevice::getServer();
        NimBLEService* service = server_->getServiceByUUID(CS_SERVICE_UUID);
        NimBLECharacteristic* rx = service->getCharacteristic(CS_CHARACTERISTIC_UUID_RX);
        tx_ = service->getCharacteristic(CS_CHARACTERISTIC_UUID_TX);
        rx->setCallbacks(this);
        tx_->setCallbacks(this);
        server_->setCallbacks(this, false);
        // In case someone connected before the filter was in place.
        for (uint16_t handle : server_->getPeerDevices()) server_->disconnect(handle);
    }

    // Kicks out whoever does not pair in time: they hold the connection and keep the real phone out.
    void check_timeout() {
        const uint16_t pending = pending_;
        if (pending != kNone && millis() - since_ms_ > kPairMs) server_->disconnect(pending);
    }

    // Like musicControl(), but without its 200 ms wait: turning the knob would make the volume lag.
    void send_control(Control c) {
        const uint8_t cmd[] = {0xAB, 0x00, 0x04, 0xFF, static_cast<uint8_t>(c >> 8), 0x80, static_cast<uint8_t>(c)};
        tx_->notify(cmd, sizeof(cmd));
    }

    void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
        since_ms_ = millis();
        pending_ = info.getConnHandle();
        subscribed_ = 0;
        NimBLEDevice::startSecurity(info.getConnHandle());
    }

    uint32_t onPassKeyDisplay() override {
        const uint32_t code = esp_random() % 1000000;
        show_code(code);
        return code;
    }

    void onAuthenticationComplete(NimBLEConnInfo& info) override {
        show_code(kNoPairCode);
        const bool ok = info.isEncrypted() && info.isAuthenticated();
        Serial.printf("[phone] pairing %s, bonds=%d\n", ok ? "OK" : "REJECTED", NimBLEDevice::getNumBonds());
        if (!ok) {
            server_->disconnect(info);
            return;
        }
        if (active_ != kNone) return;
        pending_ = kNone;
        active_ = info.getConnHandle();
        server_cb().onConnect(server_, info);
        if (subscribed_) char_cb().onSubscribe(tx_, info, subscribed_);
    }

    void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int reason) override {
        if (info.getConnHandle() == pending_) {
            pending_ = kNone;
            show_code(kNoPairCode);
        }
        if (info.getConnHandle() == active_) {
            active_ = kNone;
            server_cb().onDisconnect(server_, info, reason);  // advertises again
        } else {
            NimBLEDevice::startAdvertising();
        }
    }

    void onSubscribe(NimBLECharacteristic* c, NimBLEConnInfo& info, uint16_t value) override {
        if (info.getConnHandle() == active_) char_cb().onSubscribe(c, info, value);
        else subscribed_ = value;
    }

    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
        if (info.getConnHandle() == active_ && info.isAuthenticated()) char_cb().onWrite(c, info);
    }

private:
    static constexpr uint16_t kNone = 0xFFFF;
    static constexpr uint32_t kPairMs = 45000;
    static NimBLEServerCallbacks& server_cb() { return *g_watch; }
    static NimBLECharacteristicCallbacks& char_cb() { return *g_watch; }

    NimBLEServer* server_ = nullptr;
    NimBLECharacteristic* tx_ = nullptr;
    std::atomic<uint16_t> pending_{kNone}, active_{kNone};
    std::atomic<uint32_t> since_ms_{0};
    uint16_t subscribed_ = 0;
};
Guard g_guard;

void send_keys() {
    const MediaKey key = g_key.exchange(MediaKey::None);
    const int volume = std::max(-15, std::min(15, g_volume.exchange(0)));  // the phone has about 15 steps
    if (!g_connected) return;
    if (key == MediaKey::Previous) g_watch->musicControl(MUSIC_PREVIOUS);
    if (key == MediaKey::Toggle) g_watch->musicControl(MUSIC_TOGGLE);
    if (key == MediaKey::Next) g_watch->musicControl(MUSIC_NEXT);
    for (int i = 0; i < abs(volume); ++i) {
        g_guard.send_control(volume > 0 ? VOLUME_UP : VOLUME_DOWN);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void phone_task(void*) {
    for (;;) {
        chronos_loop();
        g_guard.check_timeout();
        send_keys();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

// The ChronosESP32 constructor uses ~12 KB of stack (more than loopTask): it is created in a temporary task.
constexpr uint32_t kInitStack = 20 * 1024;

void init_task(void* name) {
    g_watch = new ChronosESP32(static_cast<const char*>(name), CS_360x360_130_CTT);  // the closest one in its list
    g_watch->setConnectionCallback(on_connection);
    g_watch->setNotificationCallback(on_notification);
    g_watch->setRingerCallback(on_ringer);
    g_watch->setConfigurationCallback(on_config);
    g_watch->begin();
    NimBLEDevice::setSecurityAuth(true, true, true);  // remember the phone, require a code, modern encryption
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    g_guard.install();
    // After begin(): before it, the library uses a BLE characteristic not yet created and the board reboots.
    g_watch->setNotifyBattery(false);
    Serial.printf("[phone] advertising, init stack left=%u\n", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    xTaskCreatePinnedToCore(phone_task, "phone", 4096, nullptr, 1, nullptr, 0);
    vTaskDelete(nullptr);
}

template <typename T>
bool take(T& out, T& shared, bool& is_new) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!is_new) return false;
    is_new = false;
    out = shared;
    return true;
}

}  // namespace

void chronos_begin(const char* device_name) {
    xTaskCreatePinnedToCore(init_task, "phone_init", kInitStack, const_cast<char*>(device_name), 1, nullptr, 0);
}

void chronos_loop() {
    static int last = -1;
    const int level = g_battery;
    const bool charging = g_charging;
    if (level * 2 + charging != last) {
        last = level * 2 + charging;
        g_watch->setBattery(level, charging);
    }
    g_watch->loop();
}

bool chronos_connected() { return g_connected; }
void chronos_set_battery(int percent, bool charging) {
    g_battery = percent;
    g_charging = charging;
}
bool chronos_take_pair_code(uint32_t& code) { return take(code, g_code, g_code_new); }
bool chronos_take_alert(PhoneAlert& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_alerts.empty()) return false;
    out = g_alerts.front();
    g_alerts.pop_front();
    return true;
}
bool chronos_take_music(PhoneMusic& out) { return take(out, g_music, g_music_new); }
bool chronos_take_nav(PhoneNav& out) { return take(out, g_nav, g_nav_new); }
bool chronos_take_weather(PhoneWeather& out) { return take(out, g_weather, g_weather_new); }
void chronos_media(MediaKey key) { g_key = key; }
void chronos_volume(int steps) { g_volume += steps; }
