#include "gemini_live.h"

#include <string.h>

#include "json_text.h"

namespace {

constexpr char kAudioStart[] = "{\"realtimeInput\":{\"audio\":{\"mimeType\":\"audio/pcm;rate=16000\",\"data\":\"";
constexpr char kAudioFinish[] = "\"}}}";

}  // namespace

std::string gemini_setup(const std::string& instructions, const std::string& language) {
    return "{\"setup\":{\"model\":\"models/gemini-4-live\",\"generationConfig\":{\"responseModalities\":[\"AUDIO\"],"
           "\"speechConfig\":{\"languageCode\":" + json_quote(language) + "}},"
           "\"systemInstruction\":{\"parts\":[{\"text\":" + json_quote(instructions) + "}]},"
           "\"inputAudioTranscription\":{},\"outputAudioTranscription\":{}}}";
}

size_t gemini_audio(const int16_t* pcm, size_t samples, char* out) {
    static_assert(sizeof(kAudioStart) + sizeof(kAudioFinish) - 2 <= gemini_audio_size(0), "message frame too long");
    char* o = out;
    memcpy(o, kAudioStart, sizeof(kAudioStart) - 1);
    o += sizeof(kAudioStart) - 1;
    o += base64_encode(reinterpret_cast<const uint8_t*>(pcm), samples * 2, o);
    memcpy(o, kAudioFinish, sizeof(kAudioFinish) - 1);
    return o + sizeof(kAudioFinish) - 1 - out;
}

bool gemini_parse(char* json, size_t len, AiMessage& out, const std::function<void(const uint8_t*, size_t)>& audio) {
    return json_walk(json, len, [&](const char* path, JsonType type, char* v, size_t n) {
        const auto is = [path](const char* p) { return strcmp(path, p) == 0; };
        const bool yes = type == JsonType::Other && n == 4 && memcmp(v, "true", 4) == 0;
        if (is("setupComplete")) out.ready = true;
        else if (is("goAway")) out.closing = true;
        else if (is("serverContent.turnComplete")) out.turn_done = yes;
        else if (is("serverContent.interrupted")) out.interrupted = yes;
        else if (is("serverContent.inputTranscription.text")) out.heard.append(v, n);
        else if (is("serverContent.outputTranscription.text")) out.said.append(v, n);
        else if (is("serverContent.modelTurn.parts.inlineData.data")) {
            const size_t bytes = base64_decode_in_place(v, n);
            audio(reinterpret_cast<const uint8_t*>(v), bytes);
        }
    });
}

AiError gemini_error(int http_status, const std::string& reason) {
    const auto has = [&reason](const char* s) { return reason.find(s) != std::string::npos; };
    if (http_status == 429 || has("quota")) return AiError::Quota;
    if (http_status == 401 || http_status == 403 || has("API key") || has("unregistered callers")) return AiError::Key;
    return AiError::Lost;
}
