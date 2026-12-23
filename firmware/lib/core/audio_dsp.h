#pragma once
#include <stdint.h>

// Sample i of a tone of n samples, with a smooth 10 ms fade in and out to avoid clicks.
int16_t tone_sample(int i, int n, int rate_hz, int freq_hz, int amplitude);

struct AudioLevel {
    int mean = 0;  // DC offset, already removed from peak and rms
    int peak = 0;
    int rms = 0;
};
// Level of one channel in an interleaved block of `frames` frames.
AudioLevel audio_level(const int16_t* pcm, int frames, int channels, int channel);

// Gain (256 = x1) that brings peak to target, at most x max_gain.
int gain_q8(int peak, int target, int max_gain);
int16_t apply_gain(int sample, int gain);
