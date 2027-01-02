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

#include "ai_setup.h"
#include "app_control.h"
#include "net/ai_talk.h"
#include "net/radio_player.h"
#include "net/weather_client.h"
#include "net/wifi_manager.h"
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

// Our own app.
std::atomic<bool> g_app{false};        // connected: it wins over Chronos
std::atomic<bool> g_app_hello{false};  // it wants to know how the knob is
std::atomic<int> g_app_protocol{1};    // what the app understands
std::atomic<int> g_find{-1};           // 1: make the phone ring, 0: stop
bool g_ask_week = false, g_ask_state = false, g_ask_stations = false;  // only the phone task
std::deque<AppMessage> g_messages;     // complete ones, for the phone task
AppReceiver g_receiver;                // only the NimBLE task (or the test) uses it
PhoneHealth g_health;
bool g_health_new = false, g_call_over = false;

std::string clean(const String& s, int max_chars) { return clean_text(s.c_str(), max_chars); }

void on_connection(bool connected) {
    g_connected = connected;
    Serial.printf("[phone] %s\n", connected ? "connected" : "disconnected");
    if (connected) return;
    g_app = false;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_messages.clear();
    g_music = PhoneMusic();
    g_nav = PhoneNav();
    g_music_new = g_nav_new = true;
}

void set_alert(const char* app, const char* title, const char* text, bool call) {
    PhoneAlert a;
    a.app = clean_text(app, 18);
    a.title = clean_text(title, 24);
    a.text = a.title;
    const std::string body = clean_text(text, 60);
    if (!a.text.empty() && !body.empty()) a.text += ": ";
    a.text += body;
    a.call = call;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (call) g_call_over = false;
    g_alerts.push_back(a);
    if (g_alerts.size() > 10) g_alerts.pop_front();
}

void on_notification(Notification n) {
    Serial.printf("[phone] notification icon=%d title=%u chars text=%u chars\n", n.icon, n.title.length(),
                  n.message.length());
    if (!g_app) set_alert(n.app.c_str(), n.title.c_str(), n.message.c_str(), false);
}

// The library silently drops notices whose state is not 2: this shows whether the phone sent one at all.
void on_packet(uint8_t* data, int len) {
    if (len < 6) return;
    Serial.printf("[phone] packet %02X cmd=%02X len=%d\n", data[0], data[4], len);
    if (len >= 8 && data[0] == 0xAB && data[4] == 0x72) Serial.printf("[phone] notice icon=%d state=%d\n", data[6], data[7]);
}

void on_ringer(String caller, bool ringing) {
    Serial.printf("[phone] call %s\n", ringing ? "ringing" : "ended");
    if (ringing && !g_app) set_alert("", caller.c_str(), "", true);
}

void copy_music() {
    if (g_app) return;
    const MusicInfo& m = g_watch->getMusicInfo();
    Serial.printf("[phone] music state=%u title=%u artist=%u app=%u chars\n", m.state, m.title.length(),
                  m.artist.length(), m.appName.length());
    std::lock_guard<std::mutex> lock(g_mutex);
    g_music = {clean(m.title, 60), clean(m.artist, 38), clean(m.appName, 24), m.state == 1};
    g_music_new = true;
}

void copy_nav() {
    if (g_app) return;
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
    if (g_app) return;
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

// Messages of our own app. Only their type and size go to the log.
void take_piece(const uint8_t* data, size_t len) {
    AppMessage m;
    if (!g_receiver.feed(data, len, m)) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_messages.size() < 16) g_messages.push_back(m);
}

void app_route(const AppMessage& m) {
    PhoneNav n;
    n.active = m.number(1, 0) == 1;
    n.title = clean_text(m.text(2), 16);
    n.directions = clean_text(m.text(3), 70);
    n.eta = clean_text(m.text(4), 24);
    n.distance = clean_text(m.text(5), 12);
    n.duration = clean_text(m.text(6), 14);
    const std::string icon = m.text(7);
    n.has_icon = icon.size() == sizeof(n.icon);
    if (n.has_icon) memcpy(n.icon, icon.data(), sizeof(n.icon));
    std::lock_guard<std::mutex> lock(g_mutex);
    g_nav = n;
    g_nav_new = true;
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
        add_app();  // the last one, so that what Windows and the phone remember of the others stays valid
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

    void send_app(const AppMessage& m) {
        const uint16_t phone = phone_;
        if (phone == PeerRoles::kNone) return;
        const uint16_t mtu = server_->getPeerMTU(phone);
        m.each_piece(mtu > 23 ? mtu - 3 : 20, [&](const uint8_t* data, size_t n) {
            for (int i = 0; i < 20; ++i) {
                if (app_tx_->notify(data, n, phone)) return true;
                vTaskDelay(pdMS_TO_TICKS(10));
            }
            return false;
        });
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
            is_phone = roles_.paired(info.getConnHandle(), known_phone, known_pc, !known_phone_.empty());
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
        if (c == app_tx_) {
            Serial.printf("[app] subscribed=%d\n", value);
            // It counts as connected when it writes: a subscription may be one remembered from another day.
            if (!value && handle == phone_) g_app = false;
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
        if (info.getConnHandle() != phone_) return;
        if (c == app_rx_) {
            if (!g_app) g_receiver.reset();
            g_app = true;
            const NimBLEAttValue v = c->getValue();
            take_piece(v.data(), v.size());
            return;
        }
        char_cb().onWrite(c, info);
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

    void add_app() {
        NimBLEService* service = server_->createService(kAppService);
        app_rx_ = service->createCharacteristic(
            kAppRx, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN);
        app_tx_ = service->createCharacteristic(kAppTx, NIMBLE_PROPERTY::NOTIFY);
        app_rx_->setCallbacks(this);
        app_tx_->setCallbacks(this);
        service->start();
    }

    void send_report(const uint8_t (&report)[2], uint16_t handle) {
        for (int i = 0; i < 10 && !report_->notify(report, sizeof(report), handle); ++i) vTaskDelay(pdMS_TO_TICKS(10));
    }

    NimBLEServer* server_ = nullptr;
    NimBLEHIDDevice* hid_ = nullptr;
    NimBLECharacteristic *tx_ = nullptr, *report_ = nullptr, *app_rx_ = nullptr, *app_tx_ = nullptr;
    std::mutex mutex_;  // protects roles_, known_phone_, known_pc_ and save_peers_
    PeerRoles roles_;
    std::string known_phone_, known_pc_;
    bool save_peers_ = false;
    std::atomic<uint16_t> phone_{PeerRoles::kNone}, pc_{PeerRoles::kNone};
    uint16_t subscribed_ = 0;
};
Guard g_guard;

bool g_joining = false;  // the app asked for a Wi-Fi network and waits for the result

void app_setting(const AppMessage& m) {
    const std::string name = m.text(1), value = m.text(2);
    if (name == "ai_key") {
        const std::string key = clean_ai_key(value);
        const bool ok = !key.empty() && ai_talk_set_key(key);
        g_guard.send_app(AppMessage(KNOB_RESULT).put(1, name).put(2, ok));
        g_app_hello = true;
    } else if (name == "wifi") {
        const size_t line = value.find('\n');
        WifiNetwork n;
        n.ssid = value.substr(0, line);
        if (line != std::string::npos) n.password = value.substr(line + 1);
        if (n.ssid.empty()) {
            g_guard.send_app(AppMessage(KNOB_RESULT).put(1, name).put(2, 0));
            return;
        }
        wifi_join(n);
        g_joining = true;
    } else {
        bool ok = false;
        if (app_control_setting(name, value, ok)) g_guard.send_app(AppMessage(KNOB_RESULT).put(1, name).put(2, ok));
    }
}

void app_message(const AppMessage& m) {
    switch (m.type()) {
        case APP_HELLO:
            g_app_protocol = static_cast<int>(m.number(1, 1));
            g_app_hello = true;
            g_ask_week = true;
            break;
        case APP_TIME: clock_from_phone(m.number(1, 0), static_cast<int>(m.number(2, 0))); break;
        case APP_ALERT: set_alert(m.text(1).c_str(), m.text(2).c_str(), m.text(3).c_str(), m.number(4, 0) == 1); break;
        case APP_CALL_OVER: {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_call_over = true;
            break;
        }
        case APP_MUSIC: {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_music = {clean_text(m.text(1), 60), clean_text(m.text(2), 38), clean_text(m.text(3), 24), m.number(4, 0) == 1};
            g_music_new = true;
            break;
        }
        case APP_ROUTE: app_route(m); break;
        case APP_WEATHER: {
            PhoneWeather w;
            if (!app_weather(m, w)) break;
            w.city = clean_text(w.city, 20);
            std::lock_guard<std::mutex> lock(g_mutex);
            g_weather = w;
            g_weather_new = true;
            break;
        }
        case APP_PLACE: {
            WeatherPlace place;
            if (parse_weather_place(m.text(1), m.text(2), clean_text(m.text(3), 20), place)) weather_client_set_place(place);
            break;
        }
        case APP_HEALTH: {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_health = {app_steps(m), app_health(m)};
            g_health_new = true;
            break;
        }
        case APP_SETTING: app_setting(m); break;
        case APP_ASK:
            g_ask_state = true;
            g_ask_stations = g_ask_stations || m.text(1) == "stations";
            break;
        case APP_CHAT_KEPT: ai_talk_chat_kept(static_cast<uint32_t>(m.number(1, 0))); break;
        default: break;
    }
}

// For the pages of the app that show the knob. Chats go one at a time, each when the one before has been stored.
void app_report() {
    if (!g_app || g_app_protocol < 2) return;
    static uint32_t changes = 0, stations = 0;
    if (changes != app_control_changes()) {
        changes = app_control_changes();
        g_ask_state = true;
    }
    static int playing = -1;
    if (stations != radio_stations_changes() || playing != radio_station()) {
        stations = radio_stations_changes();
        playing = radio_station();
        g_ask_stations = true;
    }
    if (g_ask_state) {
        g_ask_state = false;
        g_guard.send_app(app_control_state());
        g_guard.send_app(app_control_update());
    }
    if (g_ask_stations) {
        g_ask_stations = false;
        g_guard.send_app(app_control_stations());
    }
    static uint32_t week = 0;
    if (g_app_protocol >= 3 && (g_ask_week || week != app_control_week_changes())) {
        week = app_control_week_changes();
        g_ask_week = false;
        g_guard.send_app(app_control_week());
    }
    const int find = g_find.exchange(-1);
    if (find >= 0) g_guard.send_app(AppMessage(KNOB_FIND).put(1, find));
    static uint32_t chat = 0, chat_ms = 0;
    const AiState ai = ai_talk_state();
    if (ai != AiState::Off && ai != AiState::Waiting) return;  // the conversation needs the radio
    const uint32_t next = ai_talk_next_chat();
    if (!next || (next == chat && millis() - chat_ms < 15000)) return;
    AppMessage m(KNOB_CHAT);
    if (!ai_talk_chat(next, m)) return;
    chat = next;
    chat_ms = millis();
    g_guard.send_app(m);
}

void app_poll() {
    for (;;) {
        AppMessage m;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (g_messages.empty()) break;
            m = g_messages.front();
            g_messages.pop_front();
        }
        app_message(m);
        Serial.printf("[app] message %d, stack left=%u\n", m.type(), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    }
    const WifiJoin join = wifi_join_state();
    if (g_joining && join != WifiJoin::Trying && join != WifiJoin::Idle) {
        g_joining = false;
        g_guard.send_app(AppMessage(KNOB_RESULT).put(1, "wifi").put(2, join == WifiJoin::Done));
    }
    if (!g_app) return;
    static int last = -1;
    const int now = g_battery * 8 + g_charging * 4 + wifi_connected() * 2 + ai_talk_has_key();
    if (!g_app_hello.exchange(false) && now == last) return;
    last = now;
    g_guard.send_app(AppMessage(KNOB_STATUS).put(1, kAppProtocol).put(2, g_battery).put(3, g_charging)
                         .put(4, wifi_connected()).put(5, ai_talk_has_key()));
}

void send_keys() {
    const MediaKey key = g_key.exchange(MediaKey::None);
    const int volume = std::max(-15, std::min(15, g_volume.exchange(0)));  // the phone has about 15 steps
    if (!g_connected) return;
    if (g_app) {
        constexpr const char* names[] = {"", "previous", "toggle", "next"};
        if (key != MediaKey::None) g_guard.send_app(AppMessage(KNOB_KEY).put(1, names[static_cast<int>(key)]));
        if (volume) g_guard.send_app(AppMessage(KNOB_VOLUME).put(1, volume));
        return;
    }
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
        app_poll();
        app_report();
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
    xTaskCreatePinnedToCore(phone_task, "phone", 5120, nullptr, 1, nullptr, 0);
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
bool chronos_take_health(PhoneHealth& out) { return take(out, g_health, g_health_new); }
bool chronos_take_call_over() {
    std::lock_guard<std::mutex> lock(g_mutex);
    const bool over = g_call_over;
    g_call_over = false;
    return over;
}
bool phone_app_connected() { return g_app; }
void phone_app_find(bool ring) { g_find = ring; }
void phone_app_test(const uint8_t* data, size_t len) {
    static AppReceiver receiver;
    AppMessage m;
    if (!receiver.feed(data, len, m)) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_messages.push_back(m);
}
void chronos_media(MediaKey key) { g_key = key; }
void chronos_volume(int steps) { g_volume += steps; }
bool ble_pc_connected() { return g_guard.pc_connected(); }
void ble_pc_key(PcKey key) { g_pc_key = key; }
void ble_pc_volume(int steps) { g_pc_volume += steps; }
void ble_pc_set_service(bool on) {
    Preferences prefs;
    prefs.begin("phone", false);
    prefs.putBool("nohid", !on);
    prefs.end();
    ESP.restart();
}
