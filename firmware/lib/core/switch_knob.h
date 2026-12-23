#pragma once

// Decoder for this board's knob: NOT a quadrature encoder but two switches
// (like the vendor's bidi_switch_knob.c). Each clockwise click gives a low pulse on
// channel A; each counterclockwise click, on channel B. At rest both are high (pull-up).
//
// Called with one sample of both levels at a fixed interval (1 ms on the board). Debounce: a
// channel only changes state if the new level holds for kStableSamples samples in a row, both when
// closing and opening the contact. The step counts on release (back to high), as in the factory
// firmware.
class SwitchKnobDecoder {
public:
    static constexpr int kStableSamples = 3;

    // Returns +1 (clockwise click finished), −1 (counterclockwise) or 0.
    int sample(bool a_high, bool b_high);

private:
    struct Channel {
        bool started = false;
        bool stable_high = true;
        bool pressed = false;  // the contact was seen closing (and was not just closed at boot)
        int run = 0;           // consecutive samples whose level differs from the stable one
        bool released(bool high);
    };
    Channel a_;
    Channel b_;
};
