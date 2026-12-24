#pragma once
#include <stdint.h>

// Media keys of PC mode and their codes in the USB "Consumer" page, shared by USB and Bluetooth.
enum class PcKey : uint8_t { None, Mute, Previous, Toggle, Next };

constexpr uint16_t kPcKeyUsage[] = {0, 0xE2, 0xB6, 0xCD, 0xB5};
constexpr uint16_t kPcVolumeUp = 0xE9, kPcVolumeDown = 0xEA;
