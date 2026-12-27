#pragma once
#include <stdint.h>

// Turns the board's microphone (stereo, one live channel, large DC offset) into clean mono, block by block.
class MicTrack {
public:
    explicit MicTrack(int gain) : gain_(gain) {}
    void process(const int16_t* stereo, int frames, int16_t* mono);
    int peak() const { return peak_; }  // of the last block, after the gain

private:
    int gain_, peak_ = 0;
    bool started_ = false;
    int32_t dc_[2] = {};     // offset, x256
    int64_t energy_[2] = {}; // recent, to know which channel is live
};
