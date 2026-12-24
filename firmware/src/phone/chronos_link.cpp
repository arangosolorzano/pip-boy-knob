#include "chronos_link.h"

#include <Arduino.h>
#include <ChronosESP32.h>
#include <NimBLEHIDDevice.h>
#include <Preferences.h>
#include <esp_random.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <mutex>

#include "peer_roles.h"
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
std::atomic<PcKey> g_pc_key{PcKey::None};
std::atomic<int> g_pc_volume{0};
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

// The library silently drops notices whose state is not 2: this shows whether the phone sent one at all.
void on_packet(uint8_t* data, int len) {
    if (len < 6) return;
    Serial.printf("[phone] packet %02X cmd=%02X len=%d\n", data[0], data[4], len);
    if (len >= 8 && data[0] == 0xAB && data[4] == 0x72) Serial.printf("[phone] notice icon=%d state=%d\n", data[6], data[7]);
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

// Media remote (HID over GATT) with one report: a 16-bit code of the Consumer page.
uint8_t kHidReportMap[] = {0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x15, 0x00, 0x26, 0xFF, 0x03, 0x19,
                           0x00, 0x2A, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01, 0x81, 0x00, 0xC0};

// The library accepts anyone. This filter sits in front: it does not pass on the connection, the subscription or
// any data until the phone is paired with the code. It also keeps a PC apart from the phone (see peer_roles.h).
class Guard : public NimBLEServerCallbacks, public NimBLECharacteristicCallbacks {
public:
    void install() {
        Preferences prefs;
        prefs.begin("phone", true);
        known_phone_ = prefs.getString("id", "").c_str();
        known_pc_ = prefs.getString("pc", "").c_str();
        const bool hid = !prefs.getBool("nohid", false);
        prefs.end();
        server_ = NimBLEDevice::getServer();
        NimBLEService* service = server_->getServiceByUUID(CS_SERVICE_UUID);
        NimBLECharacteristic* rx = service->getCharacteristic(CS_CHARACTERISTIC_UUID_RX);
        tx_ = service->getCharacteristic(CS_CHARACTERISTIC_UUID_TX);
        rx->setCallbacks(this);
        tx_->setCallbacks(this);
        server_->setCallbacks(this, false);
        // Services can only be added with nobody connected: someone may have got in before the filter was in place.
        NimBLEDevice::stopAdvertising();
        for (int i = 0; i < 100 && server_->getConnectedCount(); ++i) {
            for (uint16_t handle : server_->getPeerDevices()) server_->disconnect(handle);
            vTaskDelay(pdMS_TO_TICKS(20));
            NimBLEDevice::stopAdvertising();
        }
        if (hid) add_hid();
        Serial.printf("[ble] known phone=%d pc=%d, pc service=%d\n", !known_phone_.empty(), !known_pc_.empty(), hid);
    }

    // Kicks out whoever does not pair in time: they hold the connection and keep the real phone out.
    void check_timeout() {
        std::unique_lock<std::mutex> lock(mutex_);
        const uint16_t late = roles_.expired(millis());
        lock.unlock();
        if (late != PeerRoles::kNone) server_->disconnect(late);
    }

    // Visible while the phone or the PC is missing, but not during a pairing: two codes would get mixed up.
    void keep_advertising() {
        std::unique_lock<std::mutex> lock(mutex_);
        const bool wanted = roles_.count() < 2 && !roles_.pairing();
        lock.unlock();
        if (wanted && !NimBLEDevice::getAdvertising()->isAdvertising()) NimBLEDevice::startAdvertising();
    }

    // The flash is written from our task: the NimBLE one has a small stack.
    void save_known_peers() {
        std::unique_lock<std::mutex> lock(mutex_);
        if (!save_peers_) return;
        save_peers_ = false;
        const std::string id = known_phone_, pc = known_pc_;
        lock.unlock();
        Preferences prefs;
        prefs.begin("phone", false);
        prefs.putString("id", id.c_str());
        prefs.putString("pc", pc.c_str());
        prefs.end();
    }

    // Like musicControl(), but without its 200 ms wait: turning the knob would make the volume lag.
    void send_control(Control c) {
        const uint8_t cmd[] = {0xAB, 0x00, 0x04, 0xFF, static_cast<uint8_t>(c >> 8), 0x80, static_cast<uint8_t>(c)};
        tx_->notify(cmd, sizeof(cmd), phone_);
    }

    void set_battery(int percent) {
        if (hid_) hid_->setBatteryLevel(static_cast<uint8_t>(percent), true);
    }

    bool pc_connected() const { return pc_ != PeerRoles::kNone; }
    void press_pc_key(uint16_t usage) {
        const uint16_t pc = pc_;
        if (pc == PeerRoles::kNone) return;
        const uint8_t press[] = {static_cast<uint8_t>(usage), static_cast<uint8_t>(usage >> 8)};
        const uint8_t release[] = {0, 0};
        send_report(press, pc);
        send_report(release, pc);
    }

    void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
        with_roles([&] { roles_.connected(info.getConnHandle(), millis()); });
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
        const std::string id = info.getIdAddress().toString();
        bool is_phone = false;
        bool known_phone = false, known_pc = false;
        with_roles([&] {
            known_phone = id == known_phone_;
            known_pc = id == known_pc_;
            is_phone = roles_.paired(info.getConnHandle(), known_phone, known_pc);
        });
        Serial.printf("[ble] paired: known phone=%d pc=%d\n", known_phone, known_pc);
        if (is_phone) phone_arrived(info);
    }

    void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int reason) override {
        const uint16_t handle = info.getConnHandle();
        bool was_pairing = false;
        const bool was_phone = handle == phone_;
        const char* who = was_phone ? "phone" : handle == pc_ ? "pc" : "other";
        Serial.printf("[ble] %s left, reason=%d\n", who, reason);
        with_roles([&] {
            was_pairing = roles_.pairing();
            roles_.disconnected(handle);
            was_pairing = was_pairing && !roles_.pairing();
        });
        if (was_pairing) show_code(kNoPairCode);
        if (was_phone) {
            subscribed_ = 0;
            server_cb().onDisconnect(server_, info, reason);
        }
    }

    void onSubscribe(NimBLECharacteristic* c, NimBLEConnInfo& info, uint16_t value) override {
        const uint16_t handle = info.getConnHandle();
        if (c == report_) {
            with_roles([&] {
                roles_.uses_hid(handle, value != 0);
                const std::string id = info.getIdAddress().toString();
                if (roles_.pc() != handle || id == known_pc_) return;
                known_pc_ = id;
                save_peers_ = true;
            });
            Serial.printf("[pc] media remote %s, pc=%d\n", value ? "in use" : "released", pc_connected());
            return;
        }
        if (c != tx_) return;
        Serial.printf("[phone] data channel subscribed=%d\n", value);
        if (handle == phone_) {
            char_cb().onSubscribe(c, info, value);
            return;
        }
        subscribed_ = value;
        if (value) claim_phone(info);
    }

    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
        if (!info.isAuthenticated()) return;
        if (info.getConnHandle() != phone_) claim_phone(info);
        if (info.getConnHandle() == phone_) char_cb().onWrite(c, info);
    }

private:
    static NimBLEServerCallbacks& server_cb() { return *g_watch; }
    static NimBLECharacteristicCallbacks& char_cb() { return *g_watch; }

    // Changes the roles and leaves the result where any task can read it.
    template <typename F>
    void with_roles(F change) {
        std::lock_guard<std::mutex> lock(mutex_);
        change();
        phone_ = roles_.phone();
        pc_ = roles_.pc();
    }

    void claim_phone(NimBLEConnInfo& info) {
        bool is_phone = false;
        with_roles([&] { is_phone = roles_.uses_chronos(info.getConnHandle()); });
        if (is_phone) phone_arrived(info);
    }

    void phone_arrived(NimBLEConnInfo& info) {
        const std::string id = info.getIdAddress().toString();
        with_roles([&] {
            save_peers_ = save_peers_ || id != known_phone_ || id == known_pc_;
            known_phone_ = id;
            if (known_pc_ == id) known_pc_.clear();
        });
        server_cb().onConnect(server_, info);
        if (subscribed_) char_cb().onSubscribe(tx_, info, subscribed_);
    }

    void add_hid() {
        NimBLEHIDDevice* hid = hid_ = new NimBLEHIDDevice(server_);
        hid->setManufacturer("Pip-Boy Knob");
        hid->setPnp(0x02, 0x303A, 0x1001, 0x0100);
        hid->setHidInfo(0, 0x01);
        hid->setReportMap(kHidReportMap, sizeof(kHidReportMap));
        hid->setBatteryLevel(static_cast<uint8_t>(g_battery.load()));
        report_ = hid->getInputReport(1);
        report_->setCallbacks(this);
        NimBLEDevice::getAdvertising()->addServiceUUID(hid->getHidService()->getUUID());
    }

    void send_report(const uint8_t (&report)[2], uint16_t handle) {
        for (int i = 0; i < 10 && !report_->notify(report, sizeof(report), handle); ++i) vTaskDelay(pdMS_TO_TICKS(10));
    }

    NimBLEServer* server_ = nullptr;
    NimBLEHIDDevice* hid_ = nullptr;
    NimBLECharacteristic *tx_ = nullptr, *report_ = nullptr;
    std::mutex mutex_;  // protects roles_, known_phone_, known_pc_ and save_peers_
    PeerRoles roles_;
    std::string known_phone_, known_pc_;
    bool save_peers_ = false;
    std::atomic<uint16_t> phone_{PeerRoles::kNone}, pc_{PeerRoles::kNone};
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

void send_pc_keys() {
    const PcKey key = g_pc_key.exchange(PcKey::None);
    const int volume = std::max(-50, std::min(50, g_pc_volume.exchange(0)));
    if (key != PcKey::None) g_guard.press_pc_key(kPcKeyUsage[static_cast<int>(key)]);
    for (int i = 0; i < abs(volume); ++i) g_guard.press_pc_key(volume > 0 ? kPcVolumeUp : kPcVolumeDown);
}

void phone_task(void*) {
    for (;;) {
        chronos_loop();
        g_guard.check_timeout();
        g_guard.keep_advertising();
        g_guard.save_known_peers();
        send_keys();
        send_pc_keys();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

// The ChronosESP32 constructor uses ~12 KB of stack (more than loopTask): it is created in a temporary task.
constexpr uint32_t kInitStack = 20 * 1024;

void init_task(void* name) {
    g_watch = new ChronosESP32(static_cast<const char*>(name), CS_360x360_130_CTT);  // the closest one in its list
    g_watch->setConnectionCallback(on_connection);
    g_watch->setNotificationCallback(on_notification);
    g_watch->setRingerCallback(on_ringer);
    g_watch->setDataCallback(on_packet);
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
        g_guard.set_battery(level);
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
bool ble_pc_connected() { return g_guard.pc_connected(); }
void ble_pc_key(PcKey key) { g_pc_key = key; }
void ble_pc_volume(int steps) { g_pc_volume += steps; }
void ble_pc_toggle_service() {
    Preferences prefs;
    prefs.begin("phone", false);
    prefs.putBool("nohid", !prefs.getBool("nohid", false));
    prefs.end();
    ESP.restart();
}
