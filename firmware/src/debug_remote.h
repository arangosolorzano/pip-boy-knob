#pragma once

// Test remote control over the serial port (tools/remote.py): simulates gestures and knob, and sends
// screenshots. It also receives configuration files (tools/setup_knob.py). Lets the UI be checked from the PC. Call after shell_begin().
void debug_remote_begin();

// true while a screenshot is being sent: nobody else may write to Serial.
bool debug_remote_busy();

// true while a simulated gesture is being handled: it must not open the microphone. Only from the LVGL task.
bool debug_remote_acting();
