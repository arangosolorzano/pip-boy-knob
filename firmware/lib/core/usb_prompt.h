#pragma once
#include <stdint.h>

// Decides when to ask for the mode: once per connection to a PC, over USB or Bluetooth (a charger does not count).
class UsbPrompt {
public:
    explicit UsbPrompt(bool skip_first = false, uint32_t stable_ms = 1500) : stable_ms_(stable_ms), asked_(skip_first) {}
    bool update(bool host, uint32_t now_ms);  // true only once, when it is time to ask

private:
    static constexpr uint32_t kGoneMs = 2000;    // real disconnection
    uint32_t stable_ms_;  // how long the connection must hold
    bool asked_;
    bool host_ = false;
    bool started_ = false;
    uint32_t since_ms_ = 0;
};
