#pragma once
#include <stdint.h>

// Decides when to ask for the mode: once per connection to a host with data (a charger does not count).
class UsbPrompt {
public:
    explicit UsbPrompt(bool skip_first = false) : asked_(skip_first) {}
    bool update(bool host, uint32_t now_ms);  // true only once, when it is time to ask

private:
    static constexpr uint32_t kStableMs = 1500;  // stable connection
    static constexpr uint32_t kGoneMs = 2000;    // real disconnection
    bool asked_;
    bool host_ = false;
    bool started_ = false;
    uint32_t since_ms_ = 0;
};
