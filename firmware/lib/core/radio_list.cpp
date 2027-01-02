#include "radio_list.h"

#include <algorithm>

#include "phone_text.h"
#include "stations.h"

namespace {
constexpr int kNameChars = 14, kDetailChars = 7;  // what fits in a row
constexpr const char kHttp[] = "http://";         // there is no memory for TLS

bool can_play(const std::string& url) {
    if (url.compare(0, sizeof(kHttp) - 1, kHttp) != 0 || url.size() > kMaxStationUrl) return false;
    const size_t host = sizeof(kHttp) - 1;
    if (url.size() == host || url[host] == '/' || url[host] == ':') return false;
    for (const char c : url) {
        if (static_cast<unsigned char>(c) <= ' ' || static_cast<unsigned char>(c) > '~') return false;
    }
    return true;
}
}  // namespace

std::vector<RadioStation> parse_stations(const std::string& text) {
    std::vector<RadioStation> out;
    for (size_t at = 0; at < text.size() && out.size() < kMaxStations;) {
        const size_t end = std::min(text.find('\n', at), text.size());
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        const size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
        if (b == std::string::npos) continue;
        RadioStation s = {clean_text(line.substr(0, a), kNameChars), clean_text(line.substr(a + 1, b - a - 1), kDetailChars),
                          line.substr(b + 1)};
        if (!s.name.empty() && can_play(s.url)) out.push_back(std::move(s));
    }
    return out;
}

std::string stations_text(const std::vector<RadioStation>& stations) {
    std::string out;
    for (const RadioStation& s : stations) out += s.name + "\t" + s.detail + "\t" + s.url + "\n";
    return out;
}

std::vector<RadioStation> default_stations() {
    std::vector<RadioStation> out;
    for (const Station& s : kStations) out.push_back({s.name, s.detail, s.url});
    return out;
}
