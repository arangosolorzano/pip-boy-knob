#include "encoder_accum.h"

#include <stdint.h>

EncoderAccum::EncoderAccum(int counts_per_detent) : cpd_(counts_per_detent > 0 ? counts_per_detent : 1) {}

int EncoderAccum::feed(int raw_count) {
    // Unsigned subtraction (no undefined overflow) cut to signed 16 bits.
    const uint32_t diff = static_cast<uint32_t>(raw_count) - static_cast<uint32_t>(last_raw_);
    const int delta = static_cast<int16_t>(static_cast<uint16_t>(diff));
    last_raw_ = raw_count;

    rem_ += delta;
    const int steps = rem_ / cpd_;  // truncates towards zero: a full click is needed in either direction
    rem_ -= steps * cpd_;
    return steps;
}
