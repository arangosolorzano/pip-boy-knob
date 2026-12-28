#include "ai_panes.h"

#include <algorithm>

namespace {
constexpr int kLines = 2, kReadingLines = 5, kGap = 4;
}

AiPanes ai_panes(int total, int line, int frame, int question_text, bool reading_question) {
    if (question_text <= 0) return {0, total, 0};
    const int question = std::min(question_text, line * (reading_question ? kReadingLines : kLines)) + frame;
    return {question, total - question - kGap, question + kGap};
}

AiPart ai_tap(AiPart now, AiPart tapped) { return now == tapped ? AiPart::Volume : tapped; }

AiPart ai_knob(AiPart chosen, bool resting, bool question_fits, bool answer_fits) {
    if (chosen != AiPart::None) return chosen;
    if (resting && !answer_fits) return AiPart::Answer;
    if (resting && !question_fits) return AiPart::Question;
    return AiPart::Volume;
}

int ai_scroll(int at, int steps, int line, int text, int pane) {
    return std::max(0, std::min(at + steps * line, text - pane));
}

int ai_follow(int progress, int text, int pane) { return std::max(0, text - pane) * progress / 100; }
