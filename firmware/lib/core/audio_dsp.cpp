#include "audio_dsp.h"

#include <math.h>
#include <stdlib.h>

int16_t tone_sample(int i, int n, int rate_hz, int freq_hz, int amplitude) {
    const int fade = rate_hz / 100;
    const int edge = i < n - 1 - i ? i : n - 1 - i;
    const float env = edge >= fade ? 1.0f : static_cast<float>(edge) / fade;
    // Phase reduced to one cycle: no precision loss on long tones.
    const int phase = static_cast<int>(static_cast<int64_t>(i) * freq_hz % rate_hz);
    return static_cast<int16_t>(lroundf(amplitude * env * sinf(6.2831853f * phase / rate_hz)));
}

AudioLevel audio_level(const int16_t* pcm, int frames, int channels, int channel) {
    AudioLevel l;
    if (!pcm || frames <= 0) return l;
    int64_t sum = 0;
    for (int i = 0; i < frames; ++i) sum += pcm[i * channels + channel];
    l.mean = static_cast<int>(sum / frames);
    int64_t sq = 0;
    for (int i = 0; i < frames; ++i) {
        const int v = pcm[i * channels + channel] - l.mean;
        if (abs(v) > l.peak) l.peak = abs(v);
        sq += static_cast<int64_t>(v) * v;
    }
    l.rms = static_cast<int>(lround(sqrt(static_cast<double>(sq) / frames)));
    return l;
}

int gain_q8(int peak, int target, int max_gain) {
    if (peak <= 0) return 256;
    const int g = target * 256 / peak;
    return g > max_gain * 256 ? max_gain * 256 : g;
}

int16_t apply_gain(int sample, int gain) {
    const int v = static_cast<int>(static_cast<int64_t>(sample) * gain / 256);
    return static_cast<int16_t>(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
}
