#include "power.h"

#include <Arduino.h>

#include "pins.h"

namespace {
constexpr int kSamples = 16;
constexpr int kDividerRatio = 2;
}  // namespace

int power_battery_mv() {
    uint32_t sum = 0;
    for (int i = 0; i < kSamples; ++i) sum += analogReadMilliVolts(pins::BAT_ADC);
    return static_cast<int>(sum / kSamples) * kDividerRatio;
}

bool power_on_usb() { return HWCDC::isPlugged(); }
