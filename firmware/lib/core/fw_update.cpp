#include "fw_update.h"

#include <ctype.h>
#include <stdlib.h>

#include "config_parser.h"

namespace {

bool from_hex(const std::string& hex, std::string& out) {
    if (hex.empty() || hex.size() % 2) return false;
    out.clear();
    for (const char c : hex) {
        if (!isxdigit(static_cast<unsigned char>(c))) return false;
    }
    for (size_t i = 0; i < hex.size(); i += 2) out += static_cast<char>(strtol(hex.substr(i, 2).c_str(), nullptr, 16));
    return true;
}

// Takes the next number of a version and its dot. False if there is no number there.
bool next_number(const char*& p, long& n) {
    if (!isdigit(static_cast<unsigned char>(*p))) return false;
    char* end;
    n = strtol(p, &end, 10);
    p = end;
    if (*p == '.' && isdigit(static_cast<unsigned char>(p[1]))) ++p;
    return true;
}

}  // namespace

std::string FwUpdate::signed_text() const {
    static constexpr char digits[] = "0123456789abcdef";
    std::string hex;
    for (const char c : sha256) {
        hex += digits[static_cast<uint8_t>(c) >> 4];
        hex += digits[c & 15];
    }
    return "pip-boy-knob " + version + " " + std::to_string(size) + " " + hex;
}

bool parse_update(const std::string& text, FwUpdate& out) {
    auto kv = parse_key_values(text);
    FwUpdate u;
    u.version = kv["VERSION"];
    const std::string size = kv["SIZE"];
    u.size = strtoul(size.c_str(), nullptr, 10);
    if (!newer_version(u.version, "0") || u.size == 0 || u.size > kMaxFirmware || std::to_string(u.size) != size) return false;
    if (!from_hex(kv["SHA256"], u.sha256) || u.sha256.size() != 32 || !from_hex(kv["SIGNATURE"], u.signature)) return false;
    out = u;
    return true;
}

bool newer_version(const std::string& a, const std::string& b) {
    const char *p = a.c_str(), *q = b.c_str();
    int order = 0;
    while (*p || *q) {
        long x = 0, y = 0;
        if (*p && !next_number(p, x)) return false;
        if (*q && !next_number(q, y)) return false;
        if (order == 0) order = x > y ? 1 : x < y ? -1 : 0;
    }
    return !a.empty() && order > 0;
}
