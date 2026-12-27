#include "mic_track.h"

#include <algorithm>
#include <cstdlib>

void MicTrack::process(const int16_t* stereo, int frames, int16_t* mono) {
    if (frames <= 0) return;
    if (!started_) {
        started_ = true;
        for (int ch = 0; ch < 2; ++ch) {
            int64_t sum = 0;
            for (int i = 0; i < frames; ++i) sum += stereo[i * 2 + ch];
            dc_[ch] = static_cast<int32_t>(sum * 256 / frames);
        }
    }
    int64_t now[2] = {};
    for (int i = 0; i < frames; ++i) {
        for (int ch = 0; ch < 2; ++ch) {
            const int v = stereo[i * 2 + ch] - dc_[ch] / 256;
            now[ch] += static_cast<int64_t>(v) * v;
        }
    }
    for (int ch = 0; ch < 2; ++ch) energy_[ch] += now[ch] - energy_[ch] / 16;
    const int live = energy_[1] > energy_[0] ? 1 : 0;
    peak_ = 0;
    for (int i = 0; i < frames; ++i) {
        for (int ch = 0; ch < 2; ++ch) dc_[ch] += (stereo[i * 2 + ch] * 256 - dc_[ch]) / 1024;  // follows it below 3 Hz
        const int v = std::clamp<int>((stereo[i * 2 + live] - dc_[live] / 256) * gain_, -32768, 32767);
        peak_ = std::max(peak_, std::min(std::abs(v), 32767));
        mono[i] = static_cast<int16_t>(v);
    }
}
