#pragma once
#include <stdint.h>

#include <string>

// Prepares UTF-8 text from the phone for our fonts (Latin-1): drops emoji and other symbols they do not
// have, turns typographic quotes and dashes into plain ones, joins spaces and cuts to
// max_chars characters (ending in "..").
std::string clean_text(const std::string& utf8, int max_chars);

// 1-bit-per-pixel icon (rows, high bit first) → A8 enlarged `scale` times.
// dst: w*scale × h*scale bytes; w is a multiple of 8.
void expand_icon(const uint8_t* src, int w, int h, int scale, uint8_t* dst);
