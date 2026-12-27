#pragma once
#include <string>

// Full-screen keyboard: the text in the top quarter, the keys in the other three. The knob moves the cursor.
// done(false, "") on BACK, done(true, text) on OK; it has to open another screen or close this one.
// Only from the UI task.
void keyboard_view_begin();
void keyboard_view_open(const char* title, const std::string& text, size_t max, bool secret,
                        void (*done)(bool ok, const std::string& text));
bool keyboard_view_active();
void keyboard_view_mask(bool on);  // draws a secret as asterisks, for screenshots
