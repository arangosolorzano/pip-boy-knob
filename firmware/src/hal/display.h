#pragma once
#include <stdint.h>
#include <lvgl.h>

// ST77916 360x360 display over QSPI + LVGL 9 with a CRT scanline effect in the flush.
bool display_begin();                       // bus, panel, backlight, LVGL, tick and UI task
void display_set_brightness(uint8_t pct);   // 0-100
void display_set_crt(uint8_t strength);     // 0 = no scanlines and no noise
void display_set_noise_color(lv_color_t c); // colour of the old TV noise: the theme's
lv_display_t* display_get();
// Paints the first frame, turns on the backlight and starts the LVGL task (core 1).
// Call after building the initial UI: from here on only that task touches LVGL (LV_OS_NONE).
void display_start_ui_task();
uint32_t display_frame_count();             // full frames sent to the panel since boot
