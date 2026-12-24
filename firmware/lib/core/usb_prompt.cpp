#include "usb_prompt.h"

bool UsbPrompt::update(bool host, uint32_t now_ms) {
    if (!started_ || host != host_) {
        started_ = true;
        host_ = host;
        since_ms_ = now_ms;
    }
    const uint32_t stable = now_ms - since_ms_;
    if (!host_) {
        if (stable >= kGoneMs) asked_ = false;
        return false;
    }
    if (asked_ || stable < stable_ms_) return false;
    asked_ = true;
    return true;
}
