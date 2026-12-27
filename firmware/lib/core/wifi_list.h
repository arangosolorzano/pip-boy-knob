#pragma once
#include <string>
#include <vector>

#include "config_parser.h"

struct WifiFound {
    std::string ssid;
    int rssi = 0;  // dBm
    bool secured = false;
};

struct WifiRow {
    std::string ssid;
    int rssi = 0;  // 0: saved but out of range
    bool secured = false, saved = false, connected = false;
};

// Rows of the network list: the connected one first, then by signal, then the saved ones out of range.
// Several access points of one network become one row; hidden networks are left out.
std::vector<WifiRow> wifi_rows(const std::vector<WifiFound>& found, const std::vector<std::string>& saved,
                               const std::string& connected);

constexpr size_t kWifiPasswordMin = 8, kWifiPasswordMax = 64;
constexpr size_t kWifiMaxNetworks = 10;

// Puts a network first, replacing the one with the same name; the last one goes if there are too many.
// False, without changes, if the stored text could not give back the same name and password.
bool wifi_add(WifiConfig& config, const WifiNetwork& network);
bool wifi_remove(WifiConfig& config, const std::string& ssid);  // false if it was not there
