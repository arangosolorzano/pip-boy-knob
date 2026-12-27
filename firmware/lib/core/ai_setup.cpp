#include "ai_setup.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

SetupCode::SetupCode(uint32_t random) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%06u", static_cast<unsigned>(random % 1000000));
    text_ = buf;
}

bool SetupCode::check(const std::string& s) {
    if (locked()) return false;
    if (s == text_) return true;
    ++wrong_;
    return false;
}

std::string form_field(const std::string& body, const std::string& name) {
    for (size_t at = 0; at <= body.size();) {
        size_t end = body.find('&', at);
        if (end == std::string::npos) end = body.size();
        if (body.compare(at, name.size() + 1, name + "=") == 0) {
            std::string out;
            for (size_t i = at + name.size() + 1; i < end; ++i) {
                const char c = body[i];
                if (c == '%' && i + 2 < end && isxdigit(static_cast<unsigned char>(body[i + 1])) &&
                    isxdigit(static_cast<unsigned char>(body[i + 2]))) {
                    out += static_cast<char>(strtol(body.substr(i + 1, 2).c_str(), nullptr, 16));
                    i += 2;
                } else {
                    out += c == '+' ? ' ' : c;
                }
            }
            return out;
        }
        at = end + 1;
    }
    return "";
}

std::string clean_ai_key(const std::string& s) {
    const size_t from = s.find_first_not_of(" \t\r\n"), to = s.find_last_not_of(" \t\r\n");
    if (from == std::string::npos) return "";
    const std::string key = s.substr(from, to - from + 1);
    if (key.size() < 20 || key.size() > 256) return "";
    for (const char c : key) {
        if (!isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-' && c != '.') return "";
    }
    return key;
}
