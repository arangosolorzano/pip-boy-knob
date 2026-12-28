#include "json_text.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace {

constexpr int kMaxDepth = 24;

bool is_number(const char* s, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        if (!s[i] || !strchr("+-.0123456789eE", s[i])) return false;
    }
    return n > 0;
}

class Walker {
public:
    Walker(char* p, char* end, const JsonValue& value) : p_(p), end_(end), value_(value) {}

    bool run() {
        if (!read_value(0)) return false;
        skip_spaces();
        return p_ == end_;
    }

private:
    void skip_spaces() {
        while (p_ < end_ && (*p_ == ' ' || *p_ == '\n' || *p_ == '\r' || *p_ == '\t')) ++p_;
    }
    bool take(char c) {
        skip_spaces();
        if (p_ >= end_ || *p_ != c) return false;
        ++p_;
        return true;
    }
    void give(JsonType type, char* v, size_t n) {
        if (!path_.empty()) value_(path_.c_str(), type, v, n);
    }

    bool read_hex(uint32_t& v) {
        if (end_ - p_ < 4) return false;
        v = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = *p_++;
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return false;
            v = v << 4 | d;
        }
        return true;
    }
    static char* put_utf8(char* o, uint32_t c) {  // never longer than the escape it replaces
        if (c < 0x80) {
            *o++ = c;
            return o;
        }
        if (c < 0x800) {
            *o++ = 0xC0 | c >> 6;
        } else {
            if (c < 0x10000) {
                *o++ = 0xE0 | c >> 12;
            } else {
                *o++ = 0xF0 | c >> 18;
                *o++ = 0x80 | (c >> 12 & 63);
            }
            *o++ = 0x80 | (c >> 6 & 63);
        }
        *o++ = 0x80 | (c & 63);
        return o;
    }

    bool read_string(char*& s, size_t& n) {
        if (!take('"')) return false;
        s = p_;
        char* o = p_;
        while (p_ < end_ && *p_ != '"') {
            char c = *p_++;
            if (c != '\\') {
                *o++ = c;
                continue;
            }
            if (p_ >= end_) return false;
            c = *p_++;
            if (c == 'u') {
                uint32_t v = 0, low = 0;
                if (!read_hex(v)) return false;
                if (v >= 0xD800 && v < 0xDC00 && end_ - p_ >= 6 && p_[0] == '\\' && p_[1] == 'u') {
                    p_ += 2;
                    if (!read_hex(low) || low < 0xDC00 || low > 0xDFFF) return false;
                    v = 0x10000 + ((v - 0xD800) << 10) + (low - 0xDC00);
                }
                o = put_utf8(o, v);
                continue;
            }
            const char* from = "\"\\/bfnrt";
            const char* at = strchr(from, c);
            if (!c || !at) return false;
            *o++ = "\"\\/\b\f\n\r\t"[at - from];
        }
        if (p_ >= end_) return false;
        ++p_;
        n = o - s;
        return true;
    }

    bool read_object(int depth) {
        give(JsonType::Object, p_ - 1, 1);
        if (take('}')) return true;
        const size_t base = path_.size();
        do {
            char* key = nullptr;
            size_t n = 0;
            if (!read_string(key, n) || !take(':')) return false;
            if (base) path_ += '.';
            path_.append(key, n);
            if (!read_value(depth + 1)) return false;
            path_.resize(base);
        } while (take(','));
        return take('}');
    }
    bool read_array(int depth) {
        give(JsonType::Array, p_ - 1, 1);
        if (take(']')) return true;
        do {
            if (!read_value(depth + 1)) return false;
        } while (take(','));
        return take(']');
    }

    bool read_value(int depth) {
        if (depth > kMaxDepth) return false;
        skip_spaces();
        if (p_ >= end_) return false;
        if (*p_ == '{') return ++p_, read_object(depth);
        if (*p_ == '[') return ++p_, read_array(depth);
        char* s = p_;
        size_t n = 0;
        if (*p_ == '"') {
            if (!read_string(s, n)) return false;
            give(JsonType::String, s, n);
            return true;
        }
        while (p_ < end_ && *p_ && !strchr(" \n\r\t,]}", *p_)) ++p_;
        if (depth && p_ >= end_) return false;  // cut short: the number may go on
        n = p_ - s;
        const bool word = (n == 4 && (!memcmp(s, "true", 4) || !memcmp(s, "null", 4))) || (n == 5 && !memcmp(s, "false", 5));
        if (!word && !is_number(s, n)) return false;
        give(JsonType::Other, s, n);
        return true;
    }

    char *p_, *end_;
    const JsonValue& value_;
    std::string path_;
};

}  // namespace

bool json_walk(char* text, size_t len, const JsonValue& value) { return Walker(text, text + len, value).run(); }

std::string json_quote(const std::string& s) {
    std::string out = "\"";
    for (const char c : s) {
        if (static_cast<uint8_t>(c) < 0x20) {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\u%04x", c);
            out += buf;
            continue;
        }
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + '"';
}
