#include "radio_player.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <micro_mp3/mp3_decoder.h>

#include <atomic>
#include <mutex>

#include "audio_dsp.h"
#include "byte_ring.h"
#include "hal/audio.h"
#include "icy_parser.h"
#include "phone_text.h"
#include "wifi_manager.h"

namespace {

constexpr size_t kBuffer = 192 * 1024;     // 12 s at 128 kbps, in PSRAM
constexpr size_t kStartBytes = 24 * 1024;  // what must arrive before sound starts
constexpr size_t kReadChunk = 2048;
constexpr uint32_t kStallMs = 10000;
constexpr uint32_t kRetryMs = 3000;
constexpr uint32_t kStack = 12 * 1024;

std::atomic<int> g_wanted{-1}, g_volume{kRadioDefaultVolume};
std::atomic<RadioState> g_state{RadioState::Off};
TaskHandle_t g_task = nullptr;
std::mutex g_mutex;  // protects the three below
std::vector<RadioStation> g_stations;
std::string g_title;
bool g_title_new = false;
std::atomic<uint32_t> g_stations_changes{0};

void set_title(const std::string& t) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_title = clean_text(t, 60);
    g_title_new = true;
}

// Plays a decoded block, opening the output on the first one or when the rate changes.
bool play(int16_t* pcm, int frames, int channels, int rate, int& open_rate) {
    if (rate != open_rate) {
        if (open_rate) audio_out_close();
        open_rate = 0;
        if (!audio_out_open(rate)) return false;
        open_rate = rate;
    }
    const int gain = radio_gain_q8(g_volume);
    for (int i = frames - 1; i >= 0; --i) {  // backwards: mono is widened to stereo in place
        const int16_t l = pcm[i * channels], r = pcm[i * channels + channels - 1];
        pcm[i * 2] = apply_gain(l, gain);
        pcm[i * 2 + 1] = apply_gain(r, gain);
    }
    audio_out_write(pcm, frames);
    return true;
}

// Plays until the station changes or the stream breaks.
void stream(int station, uint8_t* memory, int16_t* pcm, uint8_t* chunk) {
    g_state = RadioState::Connecting;
    HTTPClient http;
    http.useHTTP10(true);  // no chunks in the middle of the audio
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setConnectTimeout(8000);
    http.setTimeout(8000);
    http.setUserAgent("PipBoyKnob");
    const char* wanted[] = {"icy-metaint"};
    http.collectHeaders(wanted, 1);
    const std::vector<RadioStation> list = radio_stations();
    if (station >= static_cast<int>(list.size()) || !http.begin(list[station].url.c_str())) return;
    http.addHeader("Icy-MetaData", "1");
    const int status = http.GET();
    Serial.printf("[radio] station=%d http=%d metaint=%s\n", station, status, http.header("icy-metaint").c_str());
    if (status != HTTP_CODE_OK) {
        http.end();
        return;
    }
    NetworkClient* net = http.getStreamPtr();
    IcyParser icy(http.header("icy-metaint").toInt());
    ByteRing ring(memory, kBuffer);
    micro_mp3::Mp3Decoder decoder;
    int open_rate = 0;
    bool playing = false;
    uint32_t last_data = millis(), last_log = millis(), busy_us = 0, underruns = 0;
    while (g_wanted == station && millis() - last_data < kStallMs) {
        // Whatever has arrived, without waiting. Metadata only shrinks it, so it always fits.
        for (int i = 0; i < 4 && ring.space() > kReadChunk; ++i) {
            const int ready = net->available();
            if (ready <= 0) break;
            const int got = net->read(chunk, std::min<size_t>(ready, kReadChunk));
            if (got <= 0) break;
            last_data = millis();
            icy.feed(chunk, got, [&](const uint8_t* d, size_t n) { ring.write(d, n); });
        }
        std::string title;
        if (icy.take_title(title)) set_title(title);
        if (ring.size() == 0 && !net->connected()) break;
        if (!playing) {
            if (ring.size() < kStartBytes) {
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }
            playing = true;
            g_state = RadioState::Playing;
        }
        size_t n = 0, used = 0, samples = 0;
        const uint8_t* in = ring.front(n);
        const uint32_t t0 = micros();
        const auto result = decoder.decode(in, n, reinterpret_cast<uint8_t*>(pcm), micro_mp3::MP3_MIN_OUTPUT_BUFFER_BYTES,
                                           used, samples);
        busy_us += micros() - t0;
        ring.drop(used);
        if (result == micro_mp3::MP3_ALLOCATION_FAILED || result == micro_mp3::MP3_INPUT_INVALID) {
            Serial.printf("[radio] decoder FAILED %d\n", (int)result);
            break;
        }
        if (samples > 0 && !play(pcm, samples, decoder.get_channels(), decoder.get_sample_rate(), open_rate)) {
            Serial.println("[radio] audio output FAILED");
            break;
        }
        if (used == 0 && samples == 0 && ring.size() < kReadChunk) {  // ran dry: fill up again
            playing = false;
            ++underruns;
            g_state = RadioState::Connecting;
        }
        if (millis() - last_log >= 5000) {
            Serial.printf("[radio] rate=%d ch=%d kbps=%d buffer=%u decode=%u%% underruns=%u stack=%u\n",
                          (int)decoder.get_sample_rate(), (int)decoder.get_channels(), (int)decoder.get_bitrate(),
                          (unsigned)ring.size(), (unsigned)(busy_us / ((millis() - last_log) * 10)), (unsigned)underruns,
                          (unsigned)uxTaskGetStackHighWaterMark(nullptr));
            last_log = millis();
            busy_us = 0;
        }
    }
    if (open_rate) audio_out_close();
    http.end();
}

void radio_task(void*) {
    auto* memory = static_cast<uint8_t*>(heap_caps_malloc(kBuffer, MALLOC_CAP_SPIRAM));
    auto* chunk = static_cast<uint8_t*>(heap_caps_malloc(kReadChunk, MALLOC_CAP_SPIRAM));
    auto* pcm = static_cast<int16_t*>(heap_caps_malloc(micro_mp3::MP3_MIN_OUTPUT_BUFFER_BYTES, MALLOC_CAP_SPIRAM));
    if (!memory || !chunk || !pcm) {
        Serial.println("[radio] memory FAILED");
        vTaskDelete(nullptr);
    }
    int last = -1;
    for (;;) {
        const int station = g_wanted;
        if (station < 0) {
            last = -1;
            g_state = RadioState::Off;
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        if (station != last) set_title("");
        last = station;
        if (wifi_connected()) stream(station, memory, pcm, chunk);
        if (g_wanted != station) continue;
        g_state = wifi_connected() ? RadioState::Connecting : RadioState::NoWifi;
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(kRetryMs));
    }
}

void want(int station) {
    g_wanted = station;
    if (g_task) xTaskNotifyGive(g_task);
}

}  // namespace

// Its stack goes to PSRAM, like the weather's: this task never writes to flash.
void radio_begin() {
    Preferences p;
    std::string saved;
    if (p.begin("radio", true)) {
        saved = p.getString("list", "").c_str();
        p.end();
    }
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_stations = parse_stations(saved);
        if (g_stations.empty()) g_stations = default_stations();
    }
    ++g_stations_changes;
    if (xTaskCreatePinnedToCoreWithCaps(radio_task, "radio", kStack, nullptr, 3, &g_task, 0, MALLOC_CAP_SPIRAM) != pdPASS) {
        Serial.println("[radio] task FAILED");
    }
}

void radio_play(int station) {
    if (station >= 0 && station < static_cast<int>(radio_stations().size())) want(station);
}
void radio_stop() { want(-1); }
std::vector<RadioStation> radio_stations() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_stations;
}
bool radio_set_stations(const std::string& text) {
    std::vector<RadioStation> list = parse_stations(text);
    if (list.empty() && !text.empty()) return false;
    radio_stop();
    const std::string saved = stations_text(list);
    Preferences p;
    if (!p.begin("radio", false)) return false;
    const bool ok = list.empty() ? !p.isKey("list") || p.remove("list") : p.putString("list", saved.c_str()) == saved.size();
    p.end();
    if (!ok) return false;
    if (list.empty()) list = default_stations();
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_stations = std::move(list);
    }
    ++g_stations_changes;
    return true;
}
uint32_t radio_stations_changes() { return g_stations_changes; }
int radio_station() { return g_wanted; }
RadioState radio_state() { return g_wanted < 0 ? RadioState::Off : g_state.load(); }
void radio_set_volume(int volume) { g_volume = std::max(0, std::min(kRadioMaxVolume, volume)); }
int radio_volume() { return g_volume; }

bool radio_take_title(std::string& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_title_new) return false;
    g_title_new = false;
    out = g_title;
    return true;
}
