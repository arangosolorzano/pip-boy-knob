#pragma once

// Knob: two switches (pins::ENC_A = clockwise, ENC_B = counterclockwise; not quadrature) read
// every 1 ms with debounce. Each step vibrates with haptics_tick().
// counts_per_detent: pulses per physical click. Call after display_begin() and haptics_begin(), and
// before display_start_ui_task().
bool knob_begin(int counts_per_detent);

// The callback gets the steps (+ clockwise, − counterclockwise) from the LVGL task: it may touch LVGL objects.
// LVGL focus is not used: the shell decides whether the knob moves the list, the subtab or a setting.
void knob_set_step_cb(void (*cb)(int steps));
