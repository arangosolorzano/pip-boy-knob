#include "audio.h"

#include <Arduino.h>
#include <driver/i2s_pdm.h>
#include <driver/i2s_std.h>
#include <esp_heap_caps.h>
#include <freertos/idf_additions.h>
#include <freertos/stream_buffer.h>

#include <atomic>

#include "audio_dsp.h"
#include "pins.h"

namespace {

constexpr int kOutRate = 48000;
constexpr int kMicRate = 16000;
constexpr int kUpsample = kOutRate / kMicRate;
constexpr int kMicBlock = 160;                     // 10 ms
constexpr size_t kMicBuffer = kMicRate * 4;        // 1 s: what a slow network may hold up a conversation
constexpr int kRecordFrames = kMicRate * 3;
constexpr int kMicSettleFrames = kMicRate / 3;  // the PDM microphone takes time to settle
// The DAC outputs 2.1 V at full scale, too much for headphones: levels stay far below.
// 500 and 1600 sounded clear but quiet on headphones: now x4.
constexpr int kBeepAmplitude = 2000;   // ~6 % of full scale
constexpr int kPlaybackPeak = 6400;    // ~20 %
constexpr int kFindAmplitude = 6400;   // it must be heard from another room, and headphones may be on
constexpr uint32_t kFindMs = 15000;
constexpr int kMaxMicGain = 16;

enum Job : uint32_t { JOB_BEEPS = 1, JOB_MIC = 2, JOB_FIND = 4 };

TaskHandle_t g_task = nullptr;
std::atomic<bool> g_finding{false};
std::atomic<AudioState> g_state{AudioState::Idle};
i2s_chan_handle_t g_tx = nullptr;
SemaphoreHandle_t g_output = nullptr;  // taken while the output is open
i2s_chan_handle_t g_rx = nullptr;
std::atomic<bool> g_mic_open{false}, g_mic_run{false};
StreamBufferHandle_t g_mic_buffer = nullptr;
TaskHandle_t g_mic_task = nullptr;
SemaphoreHandle_t g_mic_done = nullptr;

bool start_output(int rate) {
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);  // PDM only exists on I2S0
    chan.auto_clear = true;  // silence when no data arrives
    // 40 ms: enough to ride out the other tasks. No more, it is internal memory and an AI conversation leaves little.
    chan.dma_desc_num = rate > kOutRate / 2 ? 8 : 4;
    if (i2s_new_channel(&chan, &g_tx, nullptr) != ESP_OK) return false;
    i2s_std_config_t cfg = {};
    cfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(static_cast<uint32_t>(rate));
    cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    cfg.gpio_cfg.mclk = I2S_GPIO_UNUSED;
    cfg.gpio_cfg.bclk = static_cast<gpio_num_t>(pins::I2S_BCK);
    cfg.gpio_cfg.ws = static_cast<gpio_num_t>(pins::I2S_WS);
    cfg.gpio_cfg.dout = static_cast<gpio_num_t>(pins::I2S_DOUT);
    cfg.gpio_cfg.din = I2S_GPIO_UNUSED;
    if (i2s_channel_init_std_mode(g_tx, &cfg) == ESP_OK && i2s_channel_enable(g_tx) == ESP_OK) return true;
    i2s_del_channel(g_tx);
    g_tx = nullptr;
    return false;
}

bool open_output(int rate = kOutRate) {
    if (xSemaphoreTake(g_output, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
    if (start_output(rate)) return true;
    xSemaphoreGive(g_output);
    return false;
}

void close_output() {
    digitalWrite(pins::SPEAKER_EN, LOW);  // before the clock stops, so the speaker does not pop
    i2s_channel_disable(g_tx);
    i2s_del_channel(g_tx);
    g_tx = nullptr;
    xSemaphoreGive(g_output);
}

// Writes n stereo frames; sample(i) gives sample i.
int16_t g_block[256 * 2];  // one for every sound: inside play() there would be a copy for each
template <typename Fn>
void play(int n, Fn sample) {
    int16_t* const buf = g_block;
    for (int i = 0; i < n;) {
        int k = 0;
        for (; k < 256 && i < n; ++k, ++i) buf[k * 2] = buf[k * 2 + 1] = sample(i);
        size_t written = 0;
        i2s_channel_write(g_tx, buf, k * 4, &written, 1000);
    }
}

void silence(int ms) {
    play(kOutRate / 1000 * ms, [](int) { return static_cast<int16_t>(0); });
}

void start_sound() {
    silence(500);  // the DAC locks back onto the clock in silence
    digitalWrite(pins::SPEAKER_EN, HIGH);
    silence(100);  // the amplifier wakes up
}

void beep() {
    const int n = kOutRate / 4;
    play(n, [n](int i) { return tone_sample(i, n, kOutRate, 880, kBeepAmplitude); });
    silence(200);
}

bool run_beeps() {
    if (!open_output()) return false;
    g_state = AudioState::Beeping;
    start_sound();
    beep();
    beep();
    silence(200);
    close_output();
    return true;
}

bool run_find() {
    g_finding = true;
    if (!open_output()) return false;
    g_state = AudioState::Finding;
    start_sound();
    constexpr int kTone = kOutRate / 8;
    for (const uint32_t t0 = millis(); g_finding && millis() - t0 < kFindMs;) {
        for (const int hz : {880, 1320, 880, 1320}) play(kTone, [hz](int i) { return tone_sample(i, kTone, kOutRate, hz, kFindAmplitude); });
        silence(400);
    }
    close_output();
    return true;
}

// Moves the microphone to PSRAM as it arrives, so its internal memory can be small. When there is no room, the whole
// block is lost: half a sample would turn everything after it into noise.
void mic_task(void*) {
    int16_t block[kMicBlock * 2];
    while (g_mic_run) {
        size_t got = 0;
        i2s_channel_read(g_rx, block, sizeof(block), &got, 100);
        if (got && xStreamBufferSpacesAvailable(g_mic_buffer) >= got) xStreamBufferSend(g_mic_buffer, block, got, 0);
    }
    xSemaphoreGive(g_mic_done);
    vTaskSuspend(nullptr);  // stop_mic deletes it
}

bool start_mic() {
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = 4;
    chan.dma_frame_num = kMicBlock;
    if (i2s_new_channel(&chan, nullptr, &g_rx) != ESP_OK) return false;
    i2s_pdm_rx_config_t cfg = {};
    cfg.clk_cfg = I2S_PDM_RX_CLK_DEFAULT_CONFIG(kMicRate);
    // Both channels: the microphone only talks on one, so there is no need to know which.
    cfg.slot_cfg = I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    cfg.gpio_cfg.clk = static_cast<gpio_num_t>(pins::MIC_CLK);
    cfg.gpio_cfg.din = static_cast<gpio_num_t>(pins::MIC_DATA);
    if (i2s_channel_init_pdm_rx_mode(g_rx, &cfg) != ESP_OK || i2s_channel_enable(g_rx) != ESP_OK) return false;
    g_mic_buffer = xStreamBufferCreateWithCaps(kMicBuffer + 1, 1, MALLOC_CAP_SPIRAM);
    if (!g_mic_buffer) return false;
    g_mic_run = true;
    if (xTaskCreatePinnedToCoreWithCaps(mic_task, "mic", 4096, nullptr, 5, &g_mic_task, 0, MALLOC_CAP_SPIRAM) == pdPASS)
        return true;
    g_mic_task = nullptr;
    return false;
}

// Also undoes a start that stopped halfway.
void stop_mic() {
    if (g_mic_task) {
        g_mic_run = false;
        xSemaphoreTake(g_mic_done, portMAX_DELAY);
        vTaskDeleteWithCaps(g_mic_task);
        g_mic_task = nullptr;
    }
    if (g_rx) {
        i2s_channel_disable(g_rx);  // harmless if it was not enabled
        i2s_del_channel(g_rx);
        g_rx = nullptr;
    }
    if (g_mic_buffer) {
        vStreamBufferDeleteWithCaps(g_mic_buffer);
        g_mic_buffer = nullptr;
    }
}

}  // namespace

bool mic_open() {
    if (g_mic_open.exchange(true)) return false;
    if (start_mic()) {
        int16_t trash[64 * 2];
        for (int left = kMicSettleFrames; left > 0;) {
            const int got = mic_read(trash, 64, 1000);
            if (got <= 0) break;
            left -= got;
        }
        return true;
    }
    Serial.printf("[audio] microphone FAILED, dma free=%u block=%u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_DMA),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DMA));
    stop_mic();
    g_mic_open = false;
    return false;
}

int mic_read(int16_t* stereo, int frames, int timeout_ms) {
    auto* out = reinterpret_cast<uint8_t*>(stereo);
    const size_t want = frames * 4;
    const uint32_t t0 = millis();
    size_t got = 0;
    for (;;) {
        const int left = timeout_ms - static_cast<int>(millis() - t0);
        got += xStreamBufferReceive(g_mic_buffer, out + got, want - got, left > 0 ? pdMS_TO_TICKS(left) : 0);
        if (got == want || left <= 0) return got / 4;
    }
}

void mic_close() {
    stop_mic();
    g_mic_open = false;
}

namespace {

bool record(int16_t* pcm) {
    if (!mic_open()) return false;
    g_state = AudioState::Recording;
    const bool ok = mic_read(pcm, kRecordFrames, 5000) == kRecordFrames;
    mic_close();
    return ok;
}

bool run_mic() {
    auto* pcm = static_cast<int16_t*>(heap_caps_malloc(kRecordFrames * 4, MALLOC_CAP_SPIRAM));
    if (!pcm) return false;
    bool ok = record(pcm);
    if (ok) {
        const AudioLevel l = audio_level(pcm, kRecordFrames, 2, 0);
        const AudioLevel r = audio_level(pcm, kRecordFrames, 2, 1);
        Serial.printf("[audio] mic L mean=%d peak=%d rms=%d | R mean=%d peak=%d rms=%d\n", l.mean, l.peak, l.rms,
                      r.mean, r.peak, r.rms);
        const int ch = r.rms > l.rms ? 1 : 0;
        const AudioLevel& best = ch ? r : l;
        const int gain = gain_q8(best.peak, kPlaybackPeak, kMaxMicGain);
        ok = open_output();
        if (ok) {
            g_state = AudioState::Playing;
            start_sound();
            play(kRecordFrames * kUpsample, [&](int i) {
                const int a = i / kUpsample;
                const int b = a + 1 < kRecordFrames ? a + 1 : a;
                const int f = i % kUpsample;
                const int v = (pcm[a * 2 + ch] * (kUpsample - f) + pcm[b * 2 + ch] * f) / kUpsample;
                return apply_gain(v - best.mean, gain);
            });
            silence(200);
            close_output();
        }
    }
    heap_caps_free(pcm);
    return ok;
}

void audio_task(void*) {
    for (;;) {
        uint32_t jobs = 0;
        xTaskNotifyWait(0, UINT32_MAX, &jobs, portMAX_DELAY);
        bool ok = true;
        if (jobs & JOB_BEEPS) ok = run_beeps();
        if (jobs & JOB_FIND) ok = run_find() && ok;
        if (jobs & JOB_MIC) ok = run_mic() && ok;
        g_state = ok ? AudioState::Idle : AudioState::Failed;
        Serial.printf("[audio] test %s\n", ok ? "done" : "FAILED");
    }
}

void request(Job job) {
    if (g_task && (g_state == AudioState::Idle || g_state == AudioState::Failed)) xTaskNotify(g_task, job, eSetBits);
}

}  // namespace

bool audio_out_open(int rate_hz) {
    if (!open_output(rate_hz)) return false;
    start_sound();
    return true;
}
void audio_out_write(const int16_t* stereo, int frames) {
    size_t written = 0;
    i2s_channel_write(g_tx, stereo, frames * 4, &written, 1000);
}
void audio_out_close() {
    silence(100);
    close_output();
}

bool audio_begin() {
    g_output = xSemaphoreCreateBinary();
    g_mic_done = xSemaphoreCreateBinary();
    if (!g_output || !g_mic_done) return false;
    pinMode(pins::SPEAKER_EN, OUTPUT);
    digitalWrite(pins::SPEAKER_EN, LOW);
    xSemaphoreGive(g_output);
    return xTaskCreatePinnedToCore(audio_task, "audio", 4096, nullptr, 3, &g_task, 0) == pdPASS;
}
void audio_test_beeps() { request(JOB_BEEPS); }
void audio_find() { request(JOB_FIND); }
void audio_find_stop() { g_finding = false; }
void audio_test_mic() { request(JOB_MIC); }
AudioState audio_state() { return g_state; }
