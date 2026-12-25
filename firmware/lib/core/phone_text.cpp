#include "phone_text.h"

namespace {

// Reads one character at s[i] and advances i. Returns 0 if the sequence is broken (advances the minimum).
uint32_t next_code(const std::string& s, size_t& i) {
    const auto byte = [&s](size_t k) { return static_cast<uint8_t>(s[k]); };
    const uint8_t c = byte(i++);
    if (c < 0x80) return c;
    int extra = 0;
    uint32_t code = 0;
    if ((c & 0xE0) == 0xC0) { extra = 1; code = c & 0x1F; }
    else if ((c & 0xF0) == 0xE0) { extra = 2; code = c & 0x0F; }
    else if ((c & 0xF8) == 0xF0) { extra = 3; code = c & 0x07; }
    else return 0;
    for (; extra > 0; --extra) {
        if (i >= s.size() || (byte(i) & 0xC0) != 0x80) return 0;
        code = code << 6 | (byte(i++) & 0x3F);
    }
    return code;
}

const char* replacement(uint32_t code) {
    switch (code) {
        case 0x2018: case 0x2019: return "'";
        case 0x201C: case 0x201D: return "\"";
        case 0x2010: case 0x2011: case 0x2013: case 0x2014: return "-";
        case 0x2026: return "...";
        case 0x2022: return "·";
        case 0x20AC: return "EUR";
        default: return "";
    }
}

}  // namespace

std::string clean_text(const std::string& utf8, int max_chars) {
    std::string out;
    int chars = 0;
    size_t cut = 0;  // byte where max_chars - 2 characters fit
    bool space = false;
    const auto put = [&](const std::string& one) {
        if (chars == max_chars - 2) cut = out.size();
        out += one;
        ++chars;
    };
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t code = next_code(utf8, i);
        if (code == 0) continue;
        if (code <= 0x20 || code == 0xA0 || (code >= 0x2000 && code <= 0x200A) || code == 0x202F) {
            space = !out.empty();
            continue;
        }
        std::string text;
        if (code < 0x7F) text = static_cast<char>(code);
        else if (code > 0xA0 && code <= 0xFF) text = {static_cast<char>(0xC0 | code >> 6), static_cast<char>(0x80 | (code & 0x3F))};
        else text = replacement(code);
        if (text.empty()) continue;
        if (space) put(" ");
        space = false;
        if (code < 0x100 || code == 0x2022) put(text);
        else for (char c : text) put(std::string(1, c));
    }
    return chars > max_chars ? out.substr(0, cut) + ".." : out;
}

void expand_icon(const uint8_t* src, int w, int h, int scale, uint8_t* dst) {
    for (int y = 0; y < h * scale; ++y) {
        const uint8_t* row = src + (y / scale) * (w / 8);
        for (int x = 0; x < w * scale; ++x) {
            const int sx = x / scale;
            *dst++ = (row[sx / 8] >> (7 - sx % 8)) & 1 ? 255 : 0;
        }
    }
}
