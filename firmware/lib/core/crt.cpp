#include "crt.h"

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
