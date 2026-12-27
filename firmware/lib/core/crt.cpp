#include "crt.h"

#include <string.h>

void crt_scanlines(uint16_t* px, int width, int height, int y0, uint8_t strength) {
    if (strength == 0 || px == nullptr || width <= 0 || height <= 0) return;
    const uint32_t k = 256u - strength;
    int first = ((y0 & 1) == 0) ? 1 : 0;  // first buffer row with an odd absolute y
    for (int row = first; row < height; row += 2) {
        uint16_t* p = px + (long)row * width;
        for (int x = 0; x < width; ++x) {
            uint16_t c = p[x];
            uint32_t r = ((c >> 11) & 0x1F) * k >> 8;
            uint32_t g = ((c >> 5) & 0x3F) * k >> 8;
            uint32_t b = (c & 0x1F) * k >> 8;
            p[x] = (uint16_t)((r << 11) | (g << 5) | b);
        }
    }
}

namespace {

uint32_t next_random(uint32_t& s) {  // xorshift32
    s ^= s << 13;
    s ^= s >> 17;
    return s ^= s << 5;
}

uint16_t mix(uint16_t c, uint16_t tint, uint32_t k) {  // k 0-256
    const uint32_t r = ((c >> 11) * (256 - k) + (tint >> 11) * k) >> 8;
    const uint32_t g = ((c >> 5 & 0x3F) * (256 - k) + (tint >> 5 & 0x3F) * k) >> 8;
    const uint32_t b = ((c & 0x1F) * (256 - k) + (tint & 0x1F) * k) >> 8;
    return static_cast<uint16_t>(r << 11 | g << 5 | b);
}

void shift_row(uint16_t* p, int width, int shift) {
    const int n = shift < 0 ? -shift : shift;
    if (n == 0 || n >= width) return;
    const uint16_t edge = shift > 0 ? p[0] : p[width - 1];
    memmove(shift > 0 ? p + n : p, shift > 0 ? p : p + n, (width - n) * sizeof(*p));
    uint16_t* gap = shift > 0 ? p : p + width - n;
    for (int i = 0; i < n; ++i) gap[i] = edge;
}

// Jumps from speck to speck instead of visiting every pixel: the flush has to stay fast.
void grain_row(uint16_t* p, int width, int grain, uint16_t tint, uint32_t& rnd) {
    const uint32_t spread = 2 * (1 + 1024 / grain);
    for (int x = next_random(rnd) % spread; x < width;) {
        const uint32_t v = next_random(rnd);
        const uint32_t k = 24 + (v >> 8) % (48 + grain / 2);
        for (int end = x + 1 + (v & 1); x < end && x < width; ++x) p[x] = mix(p[x], tint, k);
        x += 1 + (v >> 16) % spread;
    }
}

uint16_t brightest(uint16_t a, uint16_t b) {  // channel by channel
    const auto top = [&](uint16_t mask) { return (a & mask) > (b & mask) ? a & mask : b & mask; };
    return static_cast<uint16_t>(top(0xF800) | top(0x07E0) | top(0x001F));
}

// Moves the row and adds a dim copy of it, unmoved.
void glitch_row(uint16_t* p, int width, int shift) {
    static uint16_t still[360];
    if (shift == 0 || width > 360) return;
    memcpy(still, p, width * sizeof(*p));
    shift_row(p, width, shift);
    for (int x = 0; x < width; ++x) {
        p[x] = brightest(p[x], mix(0, still[x], 77));  // 30%
    }
}

}  // namespace

void crt_noise(uint16_t* px, int width, int height, int y0, const CrtNoise& noise, uint16_t tint, uint32_t& rnd) {
    if (!noise.active() || px == nullptr || rnd == 0) return;
    for (int row = 0; row < height; ++row) {
        uint16_t* p = px + (long)row * width;
        const int y = y0 + row;
        const bool band = y >= noise.band_y && y < noise.band_y + noise.band_h;
        if (band) shift_row(p, width, noise.shift);
        for (const CrtSlice& s : noise.slice) {
            if (y >= s.y && y < s.y + s.h) {
                glitch_row(p, width, s.shift);
                break;
            }
        }
        const int grain = band && noise.band_grain > noise.grain ? noise.band_grain : noise.grain;
        if (grain) grain_row(p, width, grain, tint, rnd);
    }
}

CrtSweep crt_next_sweep(uint32_t& rnd) {
    CrtSweep s;
    s.height = 2 + static_cast<int>(next_random(rnd) % 9);
    s.travel_ms = 1800 + next_random(rnd) % 2701;
    s.pause_ms = 4000 + next_random(rnd) % 16001;
    return s;
}

int CrtNoiseClock::random(int from, int to) { return from + static_cast<int>(next_random(rnd_) % (to - from + 1)); }

CrtNoise CrtNoiseClock::update(uint32_t now, uint8_t strength) {
    CrtNoise n;
    if (!started_) {
        started_ = true;
        change_ms_ = now + random(3000, 15000);
    }
    if (static_cast<int32_t>(now - change_ms_) >= 0) {
        on_ = !on_;
        change_ms_ = now + (on_ ? random(150, 1000) : random(2000, 9000));
        const int kind = random(0, 11);  // mostly plain grain: the others stand out more
        kind_ = kind < 5 ? Kind::Grain : kind < 8 ? Kind::Tear : kind < 10 ? Kind::Roll : Kind::Glitch;
        if (on_ && kind_ == Kind::Glitch) change_ms_ = slices_ms_ = now, change_ms_ += random(100, 300);
        band_y_ = random(20, 300);
        band_h_ = kind_ == Kind::Tear ? random(6, 24) : random(24, 60);
    }
    if (!on_ || strength == 0) return n;
    if (kind_ == Kind::Glitch) {
        if (static_cast<int32_t>(now - slices_ms_) >= 0) {  // they hold for a moment: jumps, not trembling
            slices_ms_ = now + random(50, 120);
            for (CrtSlice& s : slice_) s = {random(10, 330), random(4, 28), random(4, 14) * (random(0, 1) ? 1 : -1)};
            if (random(0, 1)) slice_[2].h = 0;
        }
        for (int i = 0; i < CrtNoise::kSlices; ++i) n.slice[i] = slice_[i];
        return n;
    }
    const int level = strength * random(75, 125) / 100;  // flickers from frame to frame
    n.grain = static_cast<uint8_t>(1 + level / (kind_ == Kind::Grain ? 1 : 3));
    if (kind_ == Kind::Grain) return n;
    if (kind_ == Kind::Roll) band_y_ -= 9;  // the band climbs, like a picture out of sync
    n.band_y = band_y_;
    n.band_h = band_h_;
    n.band_grain = static_cast<uint8_t>(1 + level);
    n.shift = kind_ == Kind::Tear ? random(-7, 7) : random(-2, 2);
    return n;
}
