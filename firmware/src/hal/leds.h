#pragma once
#include "led_effects.h"

// WS2812 strip on the side (pins::LED_DATA, 12 LEDs). GPIO 0 is a strapping pin: only used once booted.
// Everything from the LVGL task (or before starting it).
bool leds_begin();
void leds_set_mode(LedMode mode);
LedMode leds_mode();
void leds_set_color(Rgb color);
void leds_test_pattern();  // 5 s: red, green, blue, white, repeated (checks the order and how many LEDs there are)
