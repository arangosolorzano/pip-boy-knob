#include "ai_panes.h"

#include <algorithm>

namespace {
constexpr int kLines = 2, kReadingLines = 5, kGap = 8;
}

AiPanes ai_panes(int total, int line, int question_text, bool reading_question) {
    const int question = std::min(question_text, line * (reading_question ? kReadingLines : kLines));
    const int y = question > 0 ? question + kGap : 0;
    return {question, total - y, y};
}

AiPart ai_tap(AiPart now, AiPart tapped, bool fits) {
    if (now == tapped) return AiPart::None;
    return fits ? now : tapped;
}

int ai_scroll(int at, int steps, int line, int text, int pane) {
    return std::max(0, std::min(at + steps * line, text - pane));
}

int ai_follow(int progress, int text, int pane) { return std::max(0, text - pane) * progress / 100; }
