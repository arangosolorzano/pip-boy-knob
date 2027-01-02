#pragma once
#include <stdint.h>

#include <string>

// Updating the knob by itself, over Wi-Fi. A small text, published next to the firmware, says what there is; its
// signature proves who made it (docs/android-app.md).
constexpr const char* kFirmwareVersion = "0.2";
constexpr size_t kMaxFirmware = 0x600000;  // a program slot of partitions_16mb.csv

struct FwUpdate {
    std::string version, sha256, signature;  // the last two in binary
    size_t size = 0;
    std::string signed_text() const;  // the exact text the signature is for
};

bool parse_update(const std::string& text, FwUpdate& out);  // false if anything is missing or wrong
bool newer_version(const std::string& a, const std::string& b);  // a is a good version, later than b
