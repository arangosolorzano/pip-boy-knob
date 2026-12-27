#include "base64_text.h"

namespace {

constexpr char kDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int digit(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    return c == '+' ? 62 : c == '/' ? 63 : -1;
}

}  // namespace

size_t base64_encode(const uint8_t* data, size_t n, char* out) {
    char* o = out;
    for (size_t i = 0; i < n; i += 3) {
        const uint32_t v = data[i] << 16 | (i + 1 < n ? data[i + 1] << 8 : 0) | (i + 2 < n ? data[i + 2] : 0);
        *o++ = kDigits[v >> 18];
        *o++ = kDigits[v >> 12 & 63];
        *o++ = i + 1 < n ? kDigits[v >> 6 & 63] : '=';
        *o++ = i + 2 < n ? kDigits[v & 63] : '=';
    }
    return o - out;
}

size_t base64_decode_in_place(char* s, size_t n) {
    size_t out = 0;
    uint32_t bits = 0;
    int count = 0;
    for (size_t i = 0; i < n; ++i) {
        const int d = digit(s[i]);
        if (d < 0) break;
        bits = (bits << 6 | d) & 0xFFFFFF;
        count += 6;
        if (count < 8) continue;
        count -= 8;
        s[out++] = static_cast<char>(bits >> count);
    }
    return out;
}
