#pragma once
#include "gesture.h"

// CST816 touch (I2C0 shared with the DRV2605) as an LVGL pointer indev + gesture classifier.
// Call after display_begin() and before display_start_ui_task().
bool touch_begin();

// x0, y0: where the gesture started. The callback runs on finger release, from the LVGL task: it may touch LVGL objects.
// While a password is typed, the log does not say where the screen was touched.
void touch_set_private(bool on);
void touch_set_gesture_cb(void (*cb)(Gesture g, int x0, int y0));
