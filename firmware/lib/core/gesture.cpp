#include "gesture.h"

#include <stdlib.h>

namespace {

constexpr int kSwipeMinPx = 60;            // minimum travel of a swipe
// Slower than this is a drag, not a swipe. On the board, natural swipes cross the
// screen in 390–664 ms: with 600, 1 in 10 failed.
constexpr uint32_t kSwipeMaxMs = 800;
constexpr int kStillMaxPx = 15;            // below this the finger counts as still
// Real quick taps last from 30 ms; the bottom edge produces phantom contacts of
// 10–21 ms (1–2 readings at 10 ms). 25 ms requires at least 3 readings.
constexpr uint32_t kTapMinMs = 25;
constexpr uint32_t kTapMaxMs = 500;
constexpr uint32_t kLongPressMinMs = 600;
constexpr int kBottomEdgeY = 300;          // bottom band where SwipeUpFromBottom starts

}  // namespace

Gesture classify_gesture(int x0, int y0, int x1, int y1, uint32_t duration_ms) {
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const int adx = abs(dx);
    const int ady = abs(dy);

    if (dx * dx + dy * dy < kStillMaxPx * kStillMaxPx) {
        if (duration_ms < kTapMinMs) return Gesture::None;  // phantom contact
        if (duration_ms < kTapMaxMs) return Gesture::Tap;
        if (duration_ms >= kLongPressMinMs) return Gesture::LongPress;
        return Gesture::None;  // 500-599 ms still: neither a tap nor a long press
    }
    if (duration_ms > kSwipeMaxMs) return Gesture::None;

    // Horizontal if |dx| > 1.5·|dy| (in integers: 2|dx| > 3|dy|).
    if (2 * adx > 3 * ady) {
        if (adx < kSwipeMinPx) return Gesture::None;
        return dx < 0 ? Gesture::SwipeLeft : Gesture::SwipeRight;
    }
    if (y0 >= kBottomEdgeY && dy <= -kSwipeMinPx) return Gesture::SwipeUpFromBottom;
    // SwipeDown: same 1.5x dominance as horizontal, but vertical.
    if (2 * ady > 3 * adx && dy >= kSwipeMinPx) return Gesture::SwipeDown;
    return Gesture::None;
}

const char* gesture_name(Gesture g) {
    switch (g) {
        case Gesture::Tap: return "TAP";
        case Gesture::LongPress: return "LONG_PRESS";
        case Gesture::SwipeLeft: return "SWIPE_LEFT";
        case Gesture::SwipeRight: return "SWIPE_RIGHT";
        case Gesture::SwipeUpFromBottom: return "SWIPE_UP_FROM_BOTTOM";
        case Gesture::SwipeDown: return "SWIPE_DOWN";
        case Gesture::None: break;
    }
    return "NONE";
}
