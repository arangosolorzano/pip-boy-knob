#include "config_parser.h"

#include <stdlib.h>

#include <algorithm>

namespace {

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    const size_t a = s.find_first_not_of(ws);
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(ws) - a + 1);
}

std::string upper(std::string s) {
    for (char& c : s) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return s;
}

// Calls fn(line) for each useful line: no BOM, surrounding spaces, blank lines or comments.
template <typename Fn>
void for_each_line(const std::string& text, Fn fn) {
    size_t pos = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(pos, end - pos));
        pos = end + 1;
        if (!line.empty() && line[0] != '#') fn(line);
    }
}

bool split(const std::string& line, std::string& key, std::string& value) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos) return false;
    key = upper(trim(line.substr(0, eq)));
    value = line.substr(eq + 1);
    return !key.empty();
}

}  // namespace

WifiConfig parse_wifi_config(const std::string& text) {
    WifiConfig c;
    bool in_network = false;
    for_each_line(text, [&](const std::string& line) {
        if (line[0] == '[') {
            in_network = upper(line) == "[NETWORK]";
            if (in_network) c.networks.emplace_back();
            return;
        }
        std::string key, value;
        if (!split(line, key, value)) return;
        value = trim(value);
        if (key == "DELETE_AFTER_IMPORT") c.delete_after_import = value == "1";
        if (!in_network) return;
        WifiNetwork& n = c.networks.back();
        if (key == "SSID") n.ssid = value;
        else if (key == "PASSWORD") n.password = value;
        else if (key == "PRIORITY") n.priority = atoi(value.c_str());
    });
    auto& v = c.networks;
    v.erase(std::remove_if(v.begin(), v.end(), [](const WifiNetwork& n) { return n.ssid.empty(); }), v.end());
    std::stable_sort(v.begin(), v.end(),
                     [](const WifiNetwork& a, const WifiNetwork& b) { return a.priority > b.priority; });
    return c;
}

std::string serialize_wifi_config(const WifiConfig& config, bool with_passwords) {
    std::string out;
    for (const WifiNetwork& n : config.networks) {
        out += "[network]\nSSID=" + n.ssid + "\nPASSWORD=" + (with_passwords ? n.password : "") +
               "\nPRIORITY=" + std::to_string(n.priority) + "\n\n";
    }
    return out;
}

std::map<std::string, std::string> parse_key_values(const std::string& text) {
    std::map<std::string, std::string> kv;
    for_each_line(text, [&](const std::string& line) {
        std::string key, value;
        if (line[0] == '[' || !split(line, key, value)) return;
        for (size_t i = 1; i < value.size(); ++i) {
            if (value[i] == '#' && (value[i - 1] == ' ' || value[i - 1] == '\t')) {
                value.resize(i);
                break;
            }
        }
        kv[key] = trim(value);
    });
    return kv;
}
