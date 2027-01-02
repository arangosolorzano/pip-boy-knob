#include "ai_talk.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_transport.h>
#include <esp_transport_ssl.h>
#include <esp_transport_ws.h>
#include <esp_wifi.h>
#include <lwip/sockets.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <optional>

#include "ai_turn.h"
#include "audio_dsp.h"
#include "byte_ring.h"
#include "chat_queue.h"
#include "hal/audio.h"
#include "i18n.h"
#include "mic_track.h"
#include "phone_text.h"
#include "radio_player.h"
#include "stations.h"
#include "tls_memory.h"
#include "wifi_manager.h"

// From the coexistence library of ESP-IDF, which does not publish them in a header.
extern "C" esp_err_t coex_enable(void);
extern "C" void coex_disable(void);

namespace {

constexpr size_t kVoice = 1024 * 1024;   // 21 s of answer; the rest waits in the network
constexpr size_t kMessage = 256 * 1024;  // longest message accepted
constexpr size_t kRead = 8 * 1024;
constexpr int kMicFrames = 640;          // 40 ms
constexpr int kPlayFrames = 480;         // 20 ms
constexpr int kMicGain = 4;
constexpr size_t kStartBytes = kGeminiOutRate * 2 / 5;  // 200 ms before the voice starts
constexpr uint32_t kReadyMs = 10000, kSilentMs = 25000, kStallMs = 15000, kKeepAliveMs = 30000;
constexpr uint32_t kWaitMs = 5 * 60 * 1000;  // for the next question
constexpr int kNetMs = 5000;
constexpr size_t kMaxText = 4000;
constexpr uint32_t kStack = 16 * 1024;

TaskHandle_t g_task = nullptr;
std::atomic<bool> g_wanted{false}, g_tapped{false};
std::atomic<AiState> g_state{AiState::Off};
std::atomic<AiError> g_error{AiError::None};
std::atomic<uint32_t> g_received{0}, g_played{0};  // bytes of the current answer
std::atomic<uint32_t> g_exchange{0};
std::mutex g_mutex;  // protects the three below
std::string g_key, g_heard, g_said;
constexpr size_t kChats = 8;
std::optional<ChatQueue> g_chats;  // also under the mutex

// Under the mutex.
void keep_chat() {
    struct tm now;
    if (g_chats) g_chats->add(local_now(now) ? time(nullptr) : 0, g_heard, g_said);
}

struct Buffers {
    uint8_t* voice;
    char *message, *up;
    int16_t *mic, *mono, *play;
};

// Sharing the radio with Bluetooth makes Wi-Fi sleep between turns: messages wait up to 160 ms and 5 s of microphone
// take 5.5 to go out. Awake they wait 12 ms. The Bluetooth link holds meanwhile. Awake is only allowed without sharing.
struct WifiAwake {
    WifiAwake() {
        coex_disable();
        if (esp_wifi_set_ps(WIFI_PS_NONE) != ESP_OK) Serial.println("[ai] Wi-Fi awake FAILED");
    }
    ~WifiAwake() {
        esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
        coex_enable();
    }
};

std::string instructions() {
    std::string s =
        "You are the voice of a small round device styled after a Pip-Boy. Everything you say is spoken aloud: answer in "
        "one to three short sentences unless asked for more, without lists or symbols. Answer in the language you are "
        "spoken to.";
    struct tm now;
    char buf[64];
    if (local_now(now) && strftime(buf, sizeof(buf), " It is %A, %d %B %Y, %H:%M.", &now)) s += buf;
    return s;
}

class Conversation {
public:
    explicit Conversation(const Buffers& b) : b_(b), ring_(b.voice, kVoice) {}

    AiError run() {
        awake_.emplace();
        AiError e = open();
        if (e == AiError::None && !audio_out_open(kGeminiOutRate)) e = AiError::Sound;
        if (e == AiError::None) {
            e = talk();
            close_mic();
            audio_out_close();
            keep();
        }
        close();
        return e;
    }

private:
    AiError open() {
        std::string headers;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (g_key.empty()) return AiError::Key;
            headers = std::string(kGeminiKeyHeader) + ": " + g_key + "\r\n";
        }
        const uint32_t t0 = millis();
        ssl_ = esp_transport_ssl_init();
        if (!ssl_) return AiError::Lost;
        esp_transport_ssl_crt_bundle_attach(ssl_, esp_crt_bundle_attach);
        ws_ = esp_transport_ws_init(ssl_);
        if (!ws_) return AiError::Lost;
        esp_transport_ws_config_t cfg = {};
        cfg.ws_path = kGeminiPath;
        cfg.user_agent = "PipBoyKnob";
        cfg.headers = headers.c_str();
        cfg.propagate_control_frames = true;  // the reason for a goodbye comes in one
        if (esp_transport_ws_set_config(ws_, &cfg) != ESP_OK) return AiError::Lost;
        if (esp_transport_connect(ws_, kGeminiHost, 443, 10000) < 0) {
            const int status = esp_transport_ws_get_upgrade_request_status(ws_);
            Serial.printf("[ai] connection FAILED http=%d\n", status);
            return gemini_error(status, "");
        }
        connected_ = true;
        // Each message goes out in two writes: without this the second may wait for the answer to the first.
        const int on = 1;
        if (setsockopt(esp_transport_get_socket(ws_), IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on)) != 0)
            Serial.println("[ai] TCP_NODELAY FAILED");
        if (!send(gemini_setup(instructions(), language() == Lang::Es ? "es" : "en-US"))) return AiError::Lost;
        while (g_wanted && !ready_ && millis() - t0 < kReadyMs + 10000) {
            if (!receive(100)) return error_;
        }
        Serial.printf("[ai] ready=%d in %u ms\n", ready_, (unsigned)(millis() - t0));
        return ready_ || !g_wanted ? AiError::None : AiError::Lost;
    }

    void close() {
        if (connected_) {
            char bye[2] = {0x03, static_cast<char>(0xE8)};  // 1000: normal
            esp_transport_ws_send_raw(ws_, frame(WS_TRANSPORT_OPCODES_CLOSE), bye, 2, 500);
            esp_transport_close(ws_);
        }
        if (ws_) esp_transport_destroy(ws_);
        if (ssl_) esp_transport_destroy(ssl_);
    }

    static ws_transport_opcodes_t frame(int opcode) {
        return static_cast<ws_transport_opcodes_t>(opcode | WS_TRANSPORT_OPCODES_FIN);
    }

    // The text is masked in place while it is sent, so it must be in RAM.
    bool send(char* text, size_t n) {
        last_sent_ = millis();
        const int sent = esp_transport_ws_send_raw(ws_, frame(WS_TRANSPORT_OPCODES_TEXT), text, n, kNetMs);
        slowest_ = std::max<uint32_t>(slowest_, millis() - last_sent_);
        if (sent >= 0) return true;
        Serial.println("[ai] sending FAILED");
        return false;
    }
    bool send(std::string text) { return send(&text[0], text.size()); }

    // Reads what has arrived, waiting for it at most wait_ms. False when the conversation is over; error_ says why.
    bool receive(int wait_ms) {
        for (int i = 0; i < 4 && ring_.space() >= kMessage; ++i) {
            const int ready = esp_transport_poll_read(ws_, i ? 0 : wait_ms);
            if (ready == 0) return true;
            if (ready < 0) return lost("poll");
            const int got = esp_transport_read(ws_, b_.message + size_, std::min(kRead, kMessage - size_), 1000);
            const auto op = esp_transport_ws_get_read_opcode(ws_);
            if (got < 0) return lost("read");
            const int frame_len = esp_transport_ws_get_read_payload_len(ws_);
            if (got == 0 && frame_len > 0) return true;  // it only had part of a record
            if (op == WS_TRANSPORT_OPCODES_CLOSE) return goodbye(got);
            if (op == WS_TRANSPORT_OPCODES_PING) {
                esp_transport_ws_send_raw(ws_, frame(WS_TRANSPORT_OPCODES_PONG), b_.message + size_, got, kNetMs);
                continue;
            }
            if (op == WS_TRANSPORT_OPCODES_PONG) continue;
            size_ += got;
            frame_got_ += got;
            if (frame_got_ >= frame_len) {
                frame_got_ = 0;
                if (esp_transport_ws_get_fin_flag(ws_)) {
                    handle();
                    size_ = 0;
                }
            }
            if (size_ >= kMessage) return lost("size");
        }
        return true;
    }

    bool lost(const char* where) {
        Serial.printf("[ai] connection lost (%s)\n", where);
        error_ = AiError::Lost;
        return false;
    }

    bool goodbye(int n) {
        const auto* p = reinterpret_cast<const uint8_t*>(b_.message + size_);
        const std::string reason(n > 2 ? b_.message + size_ + 2 : "", n > 2 ? n - 2 : 0);
        Serial.printf("[ai] closed by the service: %d %s\n", n >= 2 ? p[0] << 8 | p[1] : 0, reason.c_str());
        error_ = gemini_error(0, reason);
        return false;
    }

    void handle() {
        AiMessage m;
        bool voice = false;
        const bool ok = gemini_parse(b_.message, size_, m, [&](const uint8_t* d, size_t n) {
            voice = true;
            if (!turn_.voice()) return;
            new_exchange();
            g_received += ring_.write(d, n);
        });
        if (!ok) Serial.printf("[ai] message not understood, %u bytes\n", (unsigned)size_);
        ready_ |= m.ready;
        closing_ |= m.closing;
        last_word_ = millis();  // anything the service says counts: it only talks when there is something going on
        const bool answer = voice || !m.said.empty();
        if (!turn_.question()) m.heard.clear();
        if (!turn_.text()) m.said.clear();
        turn_done_ |= turn_.message(answer, m.turn_done || m.interrupted);
        if (m.heard.empty() && m.said.empty()) return;
        if (turn_.question()) new_exchange();
        fresh_ = true;
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_heard.size() < kMaxText) g_heard += m.heard;
        if (g_said.size() < kMaxText) g_said += m.said;
    }

    // Each exchange goes once to the phone's history.
    void keep() {
        if (!fresh_) return;
        fresh_ = false;
        std::lock_guard<std::mutex> lock(g_mutex);
        keep_chat();
    }

    // The previous exchange stays on screen until the next one begins.
    void new_exchange() {
        if (!answered_) return;
        answered_ = false;
        g_received = g_played = 0;
        std::lock_guard<std::mutex> lock(g_mutex);
        g_heard.clear();
        g_said.clear();
        ++g_exchange;
    }

    AiError talk() {
        if (!listen()) return AiError::Sound;
        while (g_wanted) {
            const AiState state = g_state;
            const bool waiting = state == AiState::Waiting;
            const bool tapped = g_tapped.exchange(false);
            // Losing the connection between questions is nothing to report: the next tap opens another.
            if (!wifi_connected()) return waiting ? AiError::None : AiError::NoWifi;
            if (!receive(waiting ? 50 : 0)) return waiting ? AiError::None : error_;
            if (waiting) {
                if (closing_ || millis() - rested_ > kWaitMs) return AiError::None;
                if (tapped && !listen()) return AiError::Sound;
                if (!tapped && !keep_open()) return AiError::None;
            } else if (tapped) {
                if (state == AiState::Listening && !send(std::string(kGeminiAudioEnd))) return AiError::Lost;
                rest();
            } else if (state == AiState::Speaking) {
                if (!speak()) return AiError::Lost;
            } else if (ring_.size() > 0 && (ring_.size() >= kStartBytes || turn_done_)) {
                close_mic();
                if (!send(std::string(kGeminiAudioEnd))) return AiError::Lost;
                g_state = AiState::Speaking;
            } else if (turn_done_) {
                rest();  // an answer without a voice
            } else {
                if (closing_) return AiError::None;
                if (millis() - last_word_ > kSilentMs) rest();
                else if (!hear()) return AiError::Lost;
            }
        }
        return AiError::None;
    }

    bool listen() {
        awake_.emplace();
        if (!mic_open()) return false;
        mic_on_ = true;
        turn_.ask();
        turn_done_ = false;
        last_word_ = window_ = millis();
        blocks_ = 0;
        g_tapped = false;  // a second tap while the microphone was starting
        g_state = AiState::Listening;
        return true;
    }

    // Nobody listens until the next tap, and Bluetooth gets its share of the radio back.
    void rest() {
        close_mic();
        turn_.rest();
        ring_.clear();
        turn_done_ = false;
        answered_ = true;
        keep();
        rested_ = millis();
        awake_.reset();
        g_state = AiState::Waiting;
    }

    void close_mic() {
        if (mic_on_) mic_close();
        mic_on_ = false;
    }

    // Two minutes without a message end the conversation: a moment of silence keeps it open.
    bool keep_open() {
        if (millis() - last_sent_ < kKeepAliveMs) return true;
        memset(b_.mono, 0, kMicFrames * 2);
        return send(b_.up, gemini_audio(b_.mono, kMicFrames, b_.up));
    }

    bool hear() {
        const int n = mic_read(b_.mic, kMicFrames, 200);
        if (n <= 0) return true;
        mic_.process(b_.mic, n, b_.mono);
        peak_ = std::max(peak_, mic_.peak());
        if (++blocks_ % 125 == 0) {
            // 125 blocks are 5000 ms of sound: more than that means the network is not keeping up.
            Serial.printf("[ai] listening, mic peak=%d, 5000 ms in %u, slowest=%u ms, stack=%u\n", peak_,
                          (unsigned)(millis() - window_), (unsigned)slowest_,
                          (unsigned)uxTaskGetStackHighWaterMark(nullptr));
            peak_ = 0;
            slowest_ = 0;
            window_ = millis();
        }
        return send(b_.up, gemini_audio(b_.mono, n, b_.up));
    }

    bool speak() {
        size_t n = 0;
        const uint8_t* in = ring_.front(n);
        n = std::min<size_t>(n, kPlayFrames * 2) & ~1u;
        if (n == 0) {
            if (turn_done_ || millis() - last_word_ > kStallMs) {
                delay(250);  // what is left in the output
                rest();
            } else {
                delay(10);
            }
            return true;
        }
        const int gain = radio_gain_q8(radio_volume());
        const auto* pcm = reinterpret_cast<const int16_t*>(in);
        for (size_t i = 0; i < n / 2; ++i) b_.play[i * 2] = b_.play[i * 2 + 1] = apply_gain(pcm[i], gain);
        ring_.drop(n);
        audio_out_write(b_.play, n / 2);
        g_played += n;
        return keep_open();
    }

    const Buffers& b_;
    ByteRing ring_;
    AiTurn turn_;
    std::optional<WifiAwake> awake_;
    MicTrack mic_{kMicGain};
    esp_transport_handle_t ssl_ = nullptr, ws_ = nullptr;
    bool mic_on_ = false, connected_ = false, ready_ = false, closing_ = false, turn_done_ = false, answered_ = true, fresh_ = false;
    size_t size_ = 0;
    int frame_got_ = 0, peak_ = 0, blocks_ = 0;
    uint32_t last_word_ = 0, last_sent_ = 0, rested_ = 0, slowest_ = 0, window_ = 0;
    AiError error_ = AiError::Lost;
};

template <typename T>
T* psram(size_t count) {
    return static_cast<T*>(heap_caps_malloc(count * sizeof(T), MALLOC_CAP_SPIRAM));
}

void ai_task(void*) {
    Buffers b = {};
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (!g_wanted) continue;
        g_error = AiError::None;
        g_state = AiState::Connecting;
        if (!b.voice) {  // only whoever talks to the AI pays for its memory
            tls_memory_in_psram();
            b = {psram<uint8_t>(kVoice), psram<char>(kMessage), psram<char>(gemini_audio_size(kMicFrames)),
                 psram<int16_t>(kMicFrames * 2), psram<int16_t>(kMicFrames), psram<int16_t>(kPlayFrames * 2)};
            if (!b.voice || !b.message || !b.up || !b.mic || !b.mono || !b.play) {
                Serial.println("[ai] memory FAILED");
                vTaskDeleteWithCaps(nullptr);
            }
        }
        radio_stop();
        g_error = wifi_connected() ? Conversation(b).run() : AiError::NoWifi;
        Serial.printf("[ai] end, error=%d\n", static_cast<int>(g_error.load()));
        g_wanted = false;
        g_state = AiState::Off;
    }
}

}  // namespace

void ai_talk_begin() {
    // Over 4 KB they go to PSRAM; growing little by little they would live in internal memory.
    g_heard.reserve(kMaxText + 1000);
    g_said.reserve(kMaxText + 1000);
    if (auto* chats = static_cast<ChatQueue::Chat*>(heap_caps_calloc(kChats, sizeof(ChatQueue::Chat), MALLOC_CAP_SPIRAM)))
        g_chats.emplace(chats, kChats);
    Preferences p;
    if (p.begin("ai", true)) {
        g_key = p.getString("gemini", "").c_str();
        p.end();
    }
    // Its stack goes to PSRAM, like the radio's: this task never writes to flash.
    if (xTaskCreatePinnedToCoreWithCaps(ai_task, "ai", kStack, nullptr, 3, &g_task, 0, MALLOC_CAP_SPIRAM) != pdPASS) {
        Serial.println("[ai] task FAILED");
        g_task = nullptr;
    }
}

void ai_talk_tap() {
    if (!g_task) return;
    const AiState state = g_state;
    if (state == AiState::Off) {
        g_wanted = true;
        xTaskNotifyGive(g_task);
    } else if (state == AiState::Connecting) {
        g_wanted = false;
    } else {
        g_tapped = true;
    }
}
void ai_talk_stop() { g_wanted = false; }
AiState ai_talk_state() { return g_state; }
AiError ai_talk_error() { return g_error; }

void ai_talk_text(std::string& heard, std::string& said) {
    std::lock_guard<std::mutex> lock(g_mutex);
    heard = clean_text(g_heard, 1000);
    said = clean_text(g_said, kMaxText);
}
uint32_t ai_talk_exchange() { return g_exchange; }
void ai_talk_sample() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_heard = "Question:";
    g_said = "Answer:";
    for (int i = 1; i <= 25; ++i) g_heard += " word " + std::to_string(i);
    for (int i = 1; i <= 60; ++i) g_said += " This is sentence " + std::to_string(i) + ".";
    ++g_exchange;
    keep_chat();
}
uint32_t ai_talk_next_chat() {
    std::lock_guard<std::mutex> lock(g_mutex);
    const ChatQueue::Chat* c = g_chats ? g_chats->front() : nullptr;
    return c ? c->id : 0;
}
bool ai_talk_chat(uint32_t id, AppMessage& out) {
    out.reserve(kAppMaxMessage + 1);
    std::lock_guard<std::mutex> lock(g_mutex);
    const ChatQueue::Chat* c = g_chats ? g_chats->front() : nullptr;
    if (!c || c->id != id) return false;
    out.put(1, std::to_string(c->id)).put(2, std::to_string(c->time)).put(3, c->question).put(4, c->answer);
    return true;
}
void ai_talk_chat_kept(uint32_t id) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_chats) g_chats->kept(id);
}
int ai_talk_progress() {
    const uint32_t all = g_received;
    return all ? static_cast<uint64_t>(g_played) * 100 / all : 0;
}

bool ai_talk_set_key(const std::string& key) {
    Preferences p;
    if (!p.begin("ai", false)) return false;
    const bool ok = p.putString("gemini", key.c_str()) == key.size();
    p.end();
    std::lock_guard<std::mutex> lock(g_mutex);
    g_key = key;
    g_error = AiError::None;
    return ok;
}
bool ai_talk_has_key() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return !g_key.empty();
}
