// Tests for the internet radio: song titles mixed into the stream, buffer and volume.
#include <unity.h>

#include <string>

#include "byte_ring.h"
#include "icy_parser.h"
#include "stations.h"

void setUp() {}
void tearDown() {}

namespace {
// Three bytes of audio, then a metadata block (length in units of 16), and so on.
std::string block(const std::string& text) {
    std::string padded = text;
    while (padded.size() % 16) padded += '\0';
    return std::string(1, static_cast<char>(padded.size() / 16)) + padded;
}
std::string feed(IcyParser& p, const std::string& in, size_t piece) {
    std::string audio;
    for (size_t i = 0; i < in.size(); i += piece) {
        const std::string part = in.substr(i, piece);
        p.feed(reinterpret_cast<const uint8_t*>(part.data()), part.size(),
               [&](const uint8_t* d, size_t n) { audio.append(reinterpret_cast<const char*>(d), n); });
    }
    return audio;
}
}  // namespace

void test_metadata_is_taken_out_whatever_the_pieces() {
    const std::string in = "abc" + block("StreamTitle='Jo Stafford - It's You';StreamUrl='x';") + "def" + block("") + "ghi";
    for (size_t piece : {1, 2, 7, 1000}) {
        IcyParser p(3);
        TEST_ASSERT_EQUAL_STRING("abcdefghi", feed(p, in, piece).c_str());
        std::string title;
        TEST_ASSERT_TRUE(p.take_title(title));
        TEST_ASSERT_EQUAL_STRING("Jo Stafford - It's You", title.c_str());
        TEST_ASSERT_FALSE(p.take_title(title));  // only when it changes
    }
}
void test_stream_without_metadata_passes_untouched() {
    IcyParser p(0);
    TEST_ASSERT_EQUAL_STRING("abcdefghi", feed(p, "abcdefghi", 4).c_str());
}
void test_broken_metadata_gives_no_title() {
    IcyParser p(3);
    TEST_ASSERT_EQUAL_STRING("abcdef", feed(p, "abc" + block("StreamTitle='cut") + "def", 5).c_str());
    std::string title;
    TEST_ASSERT_FALSE(p.take_title(title));
}
void test_ring_wraps_and_never_overflows() {
    uint8_t mem[8];
    ByteRing r(mem, sizeof(mem));
    const uint8_t in[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    TEST_ASSERT_EQUAL(5, r.write(in, 5));
    size_t n = 0;
    TEST_ASSERT_EQUAL(1, r.front(n)[0]);
    TEST_ASSERT_EQUAL(5, n);
    r.drop(4);
    TEST_ASSERT_EQUAL(7, r.write(in, 10));  // it only takes what fits
    TEST_ASSERT_EQUAL(8, r.size());
    TEST_ASSERT_EQUAL(0, r.space());
    const uint8_t want[] = {5, 1, 2, 3, 4, 5, 6, 7};
    for (uint8_t w : want) {
        TEST_ASSERT_EQUAL(w, r.front(n)[0]);
        r.drop(1);
    }
    TEST_ASSERT_EQUAL(0, r.size());
    r.drop(3);
    TEST_ASSERT_EQUAL(0, r.size());
}
void test_volume_is_gentle_and_bounded() {  // full scale is too loud for headphones on this DAC
    TEST_ASSERT_EQUAL(0, radio_gain_q8(0));
    TEST_ASSERT_EQUAL(0, radio_gain_q8(-3));
    for (int v = 1; v <= kRadioMaxVolume; ++v) TEST_ASSERT_GREATER_THAN(radio_gain_q8(v - 1), radio_gain_q8(v));
    TEST_ASSERT_EQUAL(radio_gain_q8(kRadioMaxVolume), radio_gain_q8(99));
    TEST_ASSERT_LESS_OR_EQUAL(128, radio_gain_q8(kRadioMaxVolume));
    TEST_ASSERT_LESS_OR_EQUAL(32, radio_gain_q8(kRadioDefaultVolume));
}
void test_stations_are_plain_http() {  // there is no memory for TLS
    TEST_ASSERT_EQUAL(3, kStationCount);
    for (const Station& s : kStations) {
        TEST_ASSERT_EQUAL(0, std::string(s.url).find("http://"));
        TEST_ASSERT_LESS_OR_EQUAL(18, std::string(s.name).size());
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_metadata_is_taken_out_whatever_the_pieces);
    RUN_TEST(test_stream_without_metadata_passes_untouched);
    RUN_TEST(test_broken_metadata_gives_no_title);
    RUN_TEST(test_ring_wraps_and_never_overflows);
    RUN_TEST(test_volume_is_gentle_and_bounded);
    RUN_TEST(test_stations_are_plain_http);
    return UNITY_END();
}
