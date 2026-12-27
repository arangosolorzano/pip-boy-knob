#include "wifi_list.h"

#include <algorithm>

std::vector<WifiRow> wifi_rows(const std::vector<WifiFound>& found, const std::vector<std::string>& saved,
                               const std::string& connected) {
    std::vector<WifiRow> rows;
    const auto find = [&rows](const std::string& ssid) {
        return std::find_if(rows.begin(), rows.end(), [&](const WifiRow& r) { return r.ssid == ssid; });
    };
    for (const WifiFound& f : found) {
        if (f.ssid.empty()) continue;
        const auto it = find(f.ssid);
        if (it == rows.end()) rows.push_back({f.ssid, f.rssi, f.secured});
        else if (f.rssi > it->rssi) it->rssi = f.rssi, it->secured = f.secured;
    }
    std::stable_sort(rows.begin(), rows.end(), [](const WifiRow& a, const WifiRow& b) { return a.rssi > b.rssi; });
    for (const std::string& s : saved) {
        auto it = find(s);
        if (it == rows.end()) it = rows.insert(rows.end(), WifiRow{s});
        it->saved = true;
    }
    const auto it = connected.empty() ? rows.end() : find(connected);
    if (it != rows.end()) {
        it->connected = true;
        std::rotate(rows.begin(), it, it + 1);
    }
    return rows;
}

bool wifi_add(WifiConfig& config, const WifiNetwork& network) {
    WifiConfig one;
    one.networks.push_back(network);
    const WifiConfig back = parse_wifi_config(serialize_wifi_config(one, true));
    if (back.networks.size() != 1 || back.networks[0].ssid != network.ssid || back.networks[0].password != network.password) {
        return false;
    }
    wifi_remove(config, network.ssid);
    config.networks.insert(config.networks.begin(), network);
    if (config.networks.size() > kWifiMaxNetworks) config.networks.resize(kWifiMaxNetworks);
    config.networks[0].priority = config.networks.size() > 1 ? config.networks[1].priority + 1 : 1;
    return true;
}

bool wifi_remove(WifiConfig& config, const std::string& ssid) {
    auto& v = config.networks;
    const auto it = std::remove_if(v.begin(), v.end(), [&](const WifiNetwork& n) { return n.ssid == ssid; });
    const bool removed = it != v.end();
    v.erase(it, v.end());
    return removed;
}
