#pragma once
#include <stdint.h>

// CRT scanline effect on an RGB565 block (native order, before any byte swap).
// Darkens rows whose absolute coordinate (y0 + row) is odd, scaling R, G and B
// by (256 - strength) / 256. strength = 0 changes nothing.
void crt_scanlines(uint16_t* px, int width, int height, int y0, uint8_t strength);
