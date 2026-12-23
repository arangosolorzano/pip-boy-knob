#pragma once
#include <map>
#include <string>
#include <vector>

// Configuration files on the SD card (/pipboy/config/*.txt): UTF-8 with or without BOM, LF or CRLF,
// KEY=value with optional spaces, case-insensitive keys and # comments.

struct WifiNetwork {
    std::string ssid, password;
    int priority = 0;
};

struct WifiConfig {
    std::vector<WifiNetwork> networks;  // highest priority first
    bool delete_after_import = false;
};

// wifi.txt: one [network] block per network; blocks without SSID are dropped. Here # is a comment only at the
// start of a line, because a password may contain it.
WifiConfig parse_wifi_config(const std::string& text);

// Back to wifi.txt format; without passwords if with_passwords is false.
std::string serialize_wifi_config(const WifiConfig& config, bool with_passwords);

// settings.txt and secrets.txt. Allows end-of-line comments when there is a space before the #.
std::map<std::string, std::string> parse_key_values(const std::string& text);
