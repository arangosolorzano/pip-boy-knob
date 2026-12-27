#pragma once
#include <stdint.h>

// CRT scanline effect on an RGB565 block (native order, before any byte swap).
// Darkens rows whose absolute coordinate (y0 + row) is odd, scaling R, G and B
// by (256 - strength) / 256. strength = 0 changes nothing.
void crt_scanlines(uint16_t* px, int width, int height, int y0, uint8_t strength);

// A strip of the picture out of place, with a faint echo of itself where it should be.
struct CrtSlice {
    int y = 0, h = 0, shift = 0;  // screen rows; pixels, + to the right
};

// Old TV noise: grain over the whole picture and a band of rows with its own grain, pushed sideways.
struct CrtNoise {
    uint8_t grain = 0, band_grain = 0;  // 0 = none, 255 = snow
    int band_y = 0, band_h = 0;         // screen rows
    int shift = 0;                      // pixels, + to the right
    static constexpr int kSlices = 3;
    CrtSlice slice[kSlices];  // glitch
    bool glitch() const { return slice[0].h > 0; }
    bool active() const { return grain || glitch() || (band_h > 0 && (band_grain || shift)); }
};
// Same kind of block as above. The grain is mixed from `tint` (RGB565), so it keeps the theme's colour.
void crt_noise(uint16_t* px, int width, int height, int y0, const CrtNoise& noise, uint16_t tint, uint32_t& rnd);

// One pass of the bright line that crosses the screen: every pass is different.
struct CrtSweep {
    int height;                     // pixels
    uint32_t travel_ms, pause_ms;  // time to cross, and wait before starting
};
CrtSweep crt_next_sweep(uint32_t& rnd);

// Decides when there is noise: short bursts of four kinds, at irregular intervals of 2 to 9 seconds.
class CrtNoiseClock {
public:
    explicit CrtNoiseClock(uint32_t seed) : rnd_(seed | 1) {}
    CrtNoise update(uint32_t now_ms, uint8_t strength);  // strength 0-128, as in the scanlines; 0 = never

private:
    enum class Kind { Grain, Tear, Roll, Glitch };
    int random(int from, int to);
    uint32_t rnd_;
    bool started_ = false, on_ = false;
    uint32_t change_ms_ = 0;  // when the current burst or pause ends
    Kind kind_ = Kind::Grain;
    int band_y_ = 0, band_h_ = 0;
    CrtSlice slice_[CrtNoise::kSlices];
    uint32_t slices_ms_ = 0;  // when they jump again
};
