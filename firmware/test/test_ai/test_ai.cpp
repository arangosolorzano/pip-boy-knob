// Tests for the AI by voice: messages (lib/core/json_text, base64, gemini_live), microphone and setup page.
#include <unity.h>

#include <cmath>
#include <cstring>
#include <vector>

#include "ai_panes.h"
#include "ai_setup.h"
#include "ai_turn.h"
#include "base64_text.h"
#include "gemini_live.h"
#include "json_text.h"
#include "mic_track.h"

void setUp() {}
void tearDown() {}

static std::string encode(const std::string& s) {
    std::string out(base64_size(s.size()), '\0');
    out.resize(base64_encode(reinterpret_cast<const uint8_t*>(s.data()), s.size(), &out[0]));
    return out;
}
static std::string decode(std::string s) {
    s.resize(base64_decode_in_place(&s[0], s.size()));
    return s;
}
static std::string walk(std::string json, bool* ok = nullptr) {
    std::string seen;
    const bool r = json_walk(&json[0], json.size(), [&](const char* path, JsonType, const char* v, size_t n) {
        seen += std::string(path) + "=" + std::string(v, n) + ";";
    });
    if (ok) *ok = r;
    return seen;
}
static bool well_formed(const std::string& json) {
    bool ok = false;
    walk(json, &ok);
    return ok;
}
static bool parse(std::string json, AiMessage& m, std::string* audio = nullptr) {
    return gemini_parse(&json[0], json.size(), m, [&](const uint8_t* d, size_t n) {
        if (audio) audio->append(reinterpret_cast<const char*>(d), n);
    });
}

void test_base64_encodes_every_ending() {
    TEST_ASSERT_EQUAL_STRING("", encode("").c_str());
    TEST_ASSERT_EQUAL_STRING("Zg==", encode("f").c_str());
    TEST_ASSERT_EQUAL_STRING("Zm8=", encode("fo").c_str());
    TEST_ASSERT_EQUAL_STRING("Zm9v", encode("foo").c_str());
    TEST_ASSERT_EQUAL_STRING("+/8=", encode("\xFB\xFF").c_str());
}
void test_base64_decodes_what_it_encodes() {
    std::string all;
    for (int i = 0; i < 256; ++i) all += static_cast<char>(i);
    for (size_t n : {0, 1, 2, 3, 255, 256}) TEST_ASSERT_TRUE(decode(encode(all.substr(0, n))) == all.substr(0, n));
}
void test_base64_stops_at_an_invalid_character() { TEST_ASSERT_EQUAL_STRING("foo", decode("Zm9v*Zm9v").c_str()); }

void test_json_walk_gives_the_path_of_every_value() {
    TEST_ASSERT_EQUAL_STRING("a={;a.b=1;a.c=x;d=[;d=true;d={;d.e=null;",
                             walk(R"({"a":{"b":1,"c":"x"},"d":[true,{"e":null}]})").c_str());
}
void test_json_walk_removes_escapes() {
    TEST_ASSERT_EQUAL_STRING("t=\"\\/\n\xC3\xB1\xF0\x9F\x98\x80=;", walk(R"({"t":"\"\\\/\n\u00f1\ud83d\ude00\u003d"})").c_str());
}
void test_json_walk_refuses_broken_text() {
    for (const char* bad : {"", "{", "{\"a\"", "{\"a\":\"x", "{\"a\":1", "{\"a\":1]", "[1,2", "{\"a\":\"\\u12\"}", "{\"a\":\"\\", "{} x", "{\"a\" 1}", "nope"})
        TEST_ASSERT_FALSE_MESSAGE(well_formed(bad), bad);
    std::string deep(200, '[');
    TEST_ASSERT_FALSE(well_formed(deep + std::string(200, ']')));
}
void test_json_quote_escapes_what_json_forbids() {
    TEST_ASSERT_EQUAL_STRING(R"("a\"b\\c\u000a")", json_quote("a\"b\\c\n").c_str());
}

void test_gemini_setup_asks_for_voice_and_both_transcripts() {
    const std::string seen = walk(gemini_setup("Be \"brief\"", "es"));
    TEST_ASSERT_TRUE(seen.find("setup.model=models/gemini-4-live;") != std::string::npos);
    TEST_ASSERT_TRUE(seen.find("setup.generationConfig.responseModalities=AUDIO;") != std::string::npos);
    TEST_ASSERT_TRUE(seen.find("setup.generationConfig.speechConfig.languageCode=es;") != std::string::npos);
    TEST_ASSERT_TRUE(seen.find("setup.inputAudioTranscription={;") != std::string::npos);
    TEST_ASSERT_TRUE(seen.find("setup.outputAudioTranscription={;") != std::string::npos);
    TEST_ASSERT_TRUE(seen.find("setup.systemInstruction.parts.text=Be \"brief\";") != std::string::npos);
}
void test_gemini_audio_message_carries_the_samples() {
    const int16_t pcm[] = {1, -2, 300};
    char buf[gemini_audio_size(3)];
    const size_t n = gemini_audio(pcm, 3, buf);
    TEST_ASSERT_TRUE(n > 0 && n <= sizeof(buf));
    std::string json(buf, n), data, mime;
    TEST_ASSERT_TRUE(json_walk(&json[0], json.size(), [&](const char* path, JsonType, const char* v, size_t len) {
        if (!strcmp(path, "realtimeInput.audio.data")) data.assign(v, len);
        if (!strcmp(path, "realtimeInput.audio.mimeType")) mime.assign(v, len);
    }));
    TEST_ASSERT_EQUAL_STRING("audio/pcm;rate=16000", mime.c_str());
    data = decode(data);
    TEST_ASSERT_EQUAL(6, data.size());
    TEST_ASSERT_EQUAL_MEMORY(pcm, data.data(), 6);
}
void test_gemini_reads_the_ready_message() {
    AiMessage m;
    TEST_ASSERT_TRUE(parse("{\n  \"setupComplete\": {}\n}\n", m));
    TEST_ASSERT_TRUE(m.ready);
    TEST_ASSERT_FALSE(m.turn_done);
}
void test_gemini_reads_audio_and_transcripts() {
    AiMessage m;
    std::string audio;
    TEST_ASSERT_TRUE(parse(R"({"serverContent":{"modelTurn":{"parts":[{"inlineData":{"mimeType":"audio/pcm;rate=24000","data":"Zm9v"}},{"inlineData":{"data":"Zg\u003d\u003d"}}]},"inputTranscription":{"text":"hola"},"outputTranscription":{"text":" qu\u00e9"}}})", m, &audio));
    TEST_ASSERT_EQUAL_STRING("foof", audio.c_str());
    TEST_ASSERT_EQUAL_STRING("hola", m.heard.c_str());
    TEST_ASSERT_EQUAL_STRING(" qu\xC3\xA9", m.said.c_str());
    TEST_ASSERT_FALSE(m.ready || m.turn_done || m.interrupted || m.closing);
}
void test_gemini_reads_the_end_of_a_turn() {
    AiMessage m;
    parse(R"({"serverContent":{"turnComplete":true}})", m);
    TEST_ASSERT_TRUE(m.turn_done);
    m = {};
    parse(R"({"serverContent":{"turnComplete":false,"interrupted":true}})", m);
    TEST_ASSERT_TRUE(m.interrupted);
    TEST_ASSERT_FALSE(m.turn_done);
    m = {};
    parse(R"({"goAway":{"timeLeft":"50s"}})", m);
    TEST_ASSERT_TRUE(m.closing);
}
void test_gemini_refuses_a_broken_message() {
    AiMessage m;
    TEST_ASSERT_FALSE(parse(R"({"serverContent":{"turnComplete":true)", m));
}
void test_close_reason_tells_a_bad_key_from_the_rest() {
    TEST_ASSERT_TRUE(AiError::Key == gemini_error(0, "API key not valid. Please pass a valid API key."));
    TEST_ASSERT_TRUE(AiError::Key == gemini_error(0, "Method doesn't allow unregistered callers"));
    TEST_ASSERT_TRUE(AiError::Key == gemini_error(403, ""));
    TEST_ASSERT_TRUE(AiError::Quota == gemini_error(0, "You exceeded your current quota, please check"));
    TEST_ASSERT_TRUE(AiError::Quota == gemini_error(429, ""));
    TEST_ASSERT_TRUE(AiError::Lost == gemini_error(0, "Internal error encountered."));
}

// 16 kHz stereo with a DC offset and a tone on one channel only, as the board's microphone.
static std::vector<int16_t> mic_block(int frames, int channel, int amplitude, int start = 0) {
    std::vector<int16_t> v(frames * 2, 0);
    for (int i = 0; i < frames; ++i) v[i * 2 + channel] = 1700 + amplitude * std::sin((start + i) * 0.4);
    return v;
}
static void check_mic(int channel) {
    MicTrack mic(4);
    std::vector<int16_t> mono(640);
    int low = 0, high = 0;
    for (int b = 0; b < 10; ++b) {
        const auto in = mic_block(640, channel, 500, b * 640);
        mic.process(in.data(), 640, mono.data());
        if (b < 5) continue;
        for (int16_t s : mono) low = std::min<int>(low, s), high = std::max<int>(high, s);
    }
    TEST_ASSERT_INT_WITHIN(100, 2000, high);
    TEST_ASSERT_INT_WITHIN(100, -2000, low);
}
void test_mic_uses_the_live_channel_without_offset() {
    check_mic(0);
    check_mic(1);
}
void test_mic_does_not_wrap_when_too_loud() {
    MicTrack mic(16);
    std::vector<int16_t> mono(640);
    const auto in = mic_block(640, 0, 20000);
    mic.process(in.data(), 640, mono.data());
    TEST_ASSERT_EQUAL(32767, mic.peak());
    for (int i = 0; i < 640; ++i) if (in[i * 2] > 8000) TEST_ASSERT_TRUE(mono[i] > 0);
}

void test_form_field_is_decoded() {
    const std::string body = "code=012345&key=AB%2Bc%5f-9+x&empty=&bad=%4";
    TEST_ASSERT_EQUAL_STRING("012345", form_field(body, "code").c_str());
    TEST_ASSERT_EQUAL_STRING("AB+c_-9 x", form_field(body, "key").c_str());
    TEST_ASSERT_EQUAL_STRING("", form_field(body, "empty").c_str());
    TEST_ASSERT_EQUAL_STRING("", form_field(body, "ey").c_str());
    TEST_ASSERT_EQUAL_STRING("%4", form_field(body, "bad").c_str());
}
void test_ai_key_is_trimmed_and_checked() {
    TEST_ASSERT_EQUAL_STRING("AbCdEfGhIjKlMnOpQrSt_-.9", clean_ai_key(" AbCdEfGhIjKlMnOpQrSt_-.9\r\n").c_str());
    TEST_ASSERT_EQUAL_STRING("", clean_ai_key("short").c_str());
    TEST_ASSERT_EQUAL_STRING("", clean_ai_key("AbCdEfGhIjKlMnOpQrSt\r\nHost: x").c_str());
    TEST_ASSERT_EQUAL_STRING("", clean_ai_key(std::string(257, 'a')).c_str());
}
void test_setup_code_has_six_digits_and_few_tries() {
    SetupCode code(1000042);
    TEST_ASSERT_EQUAL_STRING("000042", code.text().c_str());
    for (int i = 0; i < 4; ++i) TEST_ASSERT_FALSE(code.check("000041"));
    TEST_ASSERT_FALSE(code.locked());
    TEST_ASSERT_TRUE(code.check("000042"));
    TEST_ASSERT_FALSE(code.check(""));
    TEST_ASSERT_TRUE(code.locked());
    TEST_ASSERT_FALSE(code.check("000042"));
}

void test_panes_give_the_answer_all_the_free_space() {
    AiPanes p = ai_panes(196, 22, 6, 0, false);  // nothing asked yet
    TEST_ASSERT_EQUAL_INT(0, p.question);
    TEST_ASSERT_EQUAL_INT(0, p.answer_y);
    TEST_ASSERT_EQUAL_INT(196, p.answer);
    p = ai_panes(196, 22, 6, 22, false);  // one line and its frame
    TEST_ASSERT_EQUAL_INT(28, p.question);
    TEST_ASSERT_EQUAL_INT(196, p.answer_y + p.answer);
    TEST_ASSERT_GREATER_THAN_INT(p.question, p.answer_y);
}
void test_panes_open_a_long_question_only_while_reading_it() {
    TEST_ASSERT_EQUAL_INT(50, ai_panes(196, 22, 6, 264, false).question);
    TEST_ASSERT_EQUAL_INT(116, ai_panes(196, 22, 6, 264, true).question);
    TEST_ASSERT_EQUAL_INT(72, ai_panes(196, 22, 6, 66, true).question);
}
void test_tap_takes_the_knob_and_gives_it_back() {
    TEST_ASSERT_TRUE(ai_tap(AiPart::None, AiPart::Answer) == AiPart::Answer);
    TEST_ASSERT_TRUE(ai_tap(AiPart::Answer, AiPart::Question) == AiPart::Question);
    TEST_ASSERT_TRUE(ai_tap(AiPart::Answer, AiPart::Answer) == AiPart::Volume);
}
void test_tap_on_the_sides_always_means_volume() {
    TEST_ASSERT_TRUE(ai_tap(AiPart::None, AiPart::Volume) == AiPart::Volume);
    TEST_ASSERT_TRUE(ai_tap(AiPart::Answer, AiPart::Volume) == AiPart::Volume);
    TEST_ASSERT_TRUE(ai_tap(AiPart::Volume, AiPart::Volume) == AiPart::Volume);
}
void test_knob_obeys_the_tap_and_otherwise_does_the_useful_thing() {
    TEST_ASSERT_TRUE(ai_knob(AiPart::Volume, true, false, false) == AiPart::Volume);
    TEST_ASSERT_TRUE(ai_knob(AiPart::Question, false, true, true) == AiPart::Question);
    TEST_ASSERT_TRUE(ai_knob(AiPart::None, false, false, false) == AiPart::Volume);  // it is speaking
    TEST_ASSERT_TRUE(ai_knob(AiPart::None, true, false, false) == AiPart::Answer);
    TEST_ASSERT_TRUE(ai_knob(AiPart::None, true, false, true) == AiPart::Question);
    TEST_ASSERT_TRUE(ai_knob(AiPart::None, true, true, true) == AiPart::Volume);
}
void test_scroll_stays_inside_the_text() {
    TEST_ASSERT_EQUAL_INT(40, ai_scroll(0, 2, 20, 300, 100));
    TEST_ASSERT_EQUAL_INT(200, ai_scroll(190, 3, 20, 300, 100));
    TEST_ASSERT_EQUAL_INT(0, ai_scroll(10, -1, 20, 300, 100));
    TEST_ASSERT_EQUAL_INT(0, ai_scroll(0, 1, 20, 80, 100));
}
void test_follow_ends_at_the_last_line() {
    TEST_ASSERT_EQUAL_INT(0, ai_follow(0, 300, 100));
    TEST_ASSERT_EQUAL_INT(100, ai_follow(50, 300, 100));
    TEST_ASSERT_EQUAL_INT(200, ai_follow(100, 300, 100));
    TEST_ASSERT_EQUAL_INT(0, ai_follow(100, 80, 100));
}

void test_turn_plays_the_answer_and_says_when_it_ends() {
    AiTurn t;
    t.ask();
    TEST_ASSERT_TRUE(t.voice() && t.text() && t.question());
    TEST_ASSERT_FALSE(t.message(true, false));
    TEST_ASSERT_TRUE(t.message(false, true));
}
void test_turn_ignores_noise_between_questions() {
    AiTurn t;
    t.ask();
    t.message(true, true);
    t.rest();
    for (int i = 0; i < 2; ++i) {
        TEST_ASSERT_FALSE(t.voice() || t.text() || t.question());
        TEST_ASSERT_FALSE(t.message(true, false));
    }
}
void test_turn_keeps_the_text_of_a_stopped_answer_but_not_its_voice() {
    AiTurn t;
    t.ask();
    t.message(true, false);
    t.rest();
    TEST_ASSERT_FALSE(t.voice());
    TEST_ASSERT_TRUE(t.text());
    t.message(true, true);
    TEST_ASSERT_FALSE(t.text());
}
void test_turn_does_not_mix_a_stopped_answer_with_the_next() {
    AiTurn t;
    t.ask();
    t.message(true, false);
    t.rest();
    t.ask();
    TEST_ASSERT_TRUE(t.question());
    TEST_ASSERT_FALSE(t.voice() || t.text());
    TEST_ASSERT_FALSE(t.message(true, true));  // the old one ends
    TEST_ASSERT_TRUE(t.voice() && t.text());
    TEST_ASSERT_FALSE(t.message(false, true));  // an end without an answer is not ours either
    TEST_ASSERT_FALSE(t.message(true, false));
    TEST_ASSERT_TRUE(t.message(false, true));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_base64_encodes_every_ending);
    RUN_TEST(test_base64_decodes_what_it_encodes);
    RUN_TEST(test_base64_stops_at_an_invalid_character);
    RUN_TEST(test_json_walk_gives_the_path_of_every_value);
    RUN_TEST(test_json_walk_removes_escapes);
    RUN_TEST(test_json_walk_refuses_broken_text);
    RUN_TEST(test_json_quote_escapes_what_json_forbids);
    RUN_TEST(test_gemini_setup_asks_for_voice_and_both_transcripts);
    RUN_TEST(test_gemini_audio_message_carries_the_samples);
    RUN_TEST(test_gemini_reads_the_ready_message);
    RUN_TEST(test_gemini_reads_audio_and_transcripts);
    RUN_TEST(test_gemini_reads_the_end_of_a_turn);
    RUN_TEST(test_gemini_refuses_a_broken_message);
    RUN_TEST(test_close_reason_tells_a_bad_key_from_the_rest);
    RUN_TEST(test_mic_uses_the_live_channel_without_offset);
    RUN_TEST(test_mic_does_not_wrap_when_too_loud);
    RUN_TEST(test_form_field_is_decoded);
    RUN_TEST(test_ai_key_is_trimmed_and_checked);
    RUN_TEST(test_setup_code_has_six_digits_and_few_tries);
    RUN_TEST(test_panes_give_the_answer_all_the_free_space);
    RUN_TEST(test_panes_open_a_long_question_only_while_reading_it);
    RUN_TEST(test_tap_takes_the_knob_and_gives_it_back);
    RUN_TEST(test_tap_on_the_sides_always_means_volume);
    RUN_TEST(test_knob_obeys_the_tap_and_otherwise_does_the_useful_thing);
    RUN_TEST(test_scroll_stays_inside_the_text);
    RUN_TEST(test_follow_ends_at_the_last_line);
    RUN_TEST(test_turn_plays_the_answer_and_says_when_it_ends);
    RUN_TEST(test_turn_ignores_noise_between_questions);
    RUN_TEST(test_turn_keeps_the_text_of_a_stopped_answer_but_not_its_voice);
    RUN_TEST(test_turn_does_not_mix_a_stopped_answer_with_the_next);
    return UNITY_END();
}
