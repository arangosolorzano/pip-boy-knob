#pragma once
#include <stddef.h>
#include <stdint.h>

#include <functional>
#include <string>

#include "base64_text.h"

// What any voice service tells the knob; the audio goes apart.
struct AiMessage {
    bool ready = false;        // it can be spoken to
    bool turn_done = false;    // the answer is complete
    bool interrupted = false;  // the answer was cut short
    bool closing = false;      // the service will soon close the conversation
    std::string heard, said;   // pieces of transcript, to be appended
};
enum class AiError { None, NoWifi, Key, Quota, Lost, Sound };

// Gemini Live: one WebSocket with JSON messages. The key travels in a header, not in the address.
constexpr const char* kGeminiHost = "generativelanguage.googleapis.com";
constexpr const char* kGeminiPath = "/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent";
constexpr const char* kGeminiKeyHeader = "x-goog-api-key";
constexpr int kGeminiInRate = 16000, kGeminiOutRate = 24000;

// gemini-4-live: free without a daily limit (2026-12). gemini-live-1, the one Google recommends, allows 20 requests a day.
std::string gemini_setup(const std::string& instructions, const std::string& language);
constexpr size_t gemini_audio_size(size_t samples) { return base64_size(samples * 2) + 96; }
size_t gemini_audio(const int16_t* pcm, size_t samples, char* out);  // out: gemini_audio_size(samples)
constexpr const char* kGeminiAudioEnd = "{\"realtimeInput\":{\"audioStreamEnd\":true}}";  // the microphone pauses

// Modifies json. audio gets 16-bit mono samples at kGeminiOutRate.
bool gemini_parse(char* json, size_t len, AiMessage& out, const std::function<void(const uint8_t*, size_t)>& audio);
AiError gemini_error(int http_status, const std::string& close_reason);
