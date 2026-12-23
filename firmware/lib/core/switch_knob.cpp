#include "switch_knob.h"

// Returns true when the channel goes, once debounced, from closed (low) to open (high).
bool SwitchKnobDecoder::Channel::released(bool high) {
    if (!started) {  // the first sample sets the state: a contact closed at boot is not a click
        started = true;
        stable_high = high;
        return false;
    }
    if (high == stable_high) {
        run = 0;
        return false;
    }
    if (++run < kStableSamples) return false;
    stable_high = high;
    run = 0;
    if (!high) {  // closed contact: the click counts on release
        pressed = true;
        return false;
    }
    const bool was_pressed = pressed;
    pressed = false;
    return was_pressed;
}

int SwitchKnobDecoder::sample(bool a_high, bool b_high) {
    int steps = 0;
    if (a_.released(a_high)) ++steps;
    if (b_.released(b_high)) --steps;
    return steps;
}
