#pragma once

// Turns the absolute reading of the knob's pulse counter into steps (physical clicks).
// On this board knob.cpp keeps the counter using SwitchKnobDecoder (1 pulse per click, cpd = 1);
// it also works for a quadrature encoder with several counts per click.
//
// A step is one physical click (counts_per_detent counts). The remainder is kept between calls,
// also when reversing: the counter starts at rest on a click and loses no counts, so
// steps land exactly on each click, and a ±1 count bounce at rest never produces
// steps. The difference between readings is taken in 16 bits: a counter going from 32767 to −32768
// counts 1, not 65535.
class EncoderAccum {
public:
    explicit EncoderAccum(int counts_per_detent);

    // Takes the absolute reading and returns the full steps (+ clockwise, − counterclockwise)
    // since the previous call.
    int feed(int raw_count);

private:
    int cpd_;
    int last_raw_ = 0;
    int rem_ = 0;  // counts since the last step, |rem_| < cpd_
};
