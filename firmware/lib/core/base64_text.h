#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr size_t base64_size(size_t n) { return (n + 2) / 3 * 4; }
size_t base64_encode(const uint8_t* data, size_t n, char* out);  // writes base64_size(n) characters, no final zero
size_t base64_decode_in_place(char* s, size_t n);  // returns the bytes; stops at padding or anything invalid
