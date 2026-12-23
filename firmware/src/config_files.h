#pragma once
#include <stddef.h>

// Configuration files on the SD card (templates in docs/templates/).
constexpr const char* kConfigDir = "/pipboy/config";
constexpr const char* kWifiFile = "/pipboy/config/wifi.txt";
constexpr const char* kWifiImportedFile = "/pipboy/config/wifi.txt.imported";
constexpr const char* kSettingsFile = "/pipboy/config/settings.txt";
constexpr size_t kConfigMaxBytes = 4096;
