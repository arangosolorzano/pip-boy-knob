#pragma once
#include <stdint.h>

// Touch gestures recognised on the 360x360 screen.
enum class Gesture { None, Tap, LongPress, SwipeLeft, SwipeRight, SwipeUpFromBottom, SwipeDown };

// Classifies a complete touch from its start point, end point and duration.
// Thresholds in gesture.cpp: swipe ≥ 60 px in ≤ 800 ms; Tap < 15 px and 25–499 ms;
// LongPress < 15 px and ≥ 600 ms; SwipeUpFromBottom only if it starts at y ≥ 300.
Gesture classify_gesture(int x0, int y0, int x1, int y1, uint32_t duration_ms);

// Gesture name in upper case (logs and test screen), e.g. "SWIPE_LEFT".
const char* gesture_name(Gesture g);
