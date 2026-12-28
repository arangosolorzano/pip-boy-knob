#pragma once

// How the AI tab shares its space between the question and the answer, and which of the two the knob scrolls.
enum class AiPart { None, Question, Answer };

struct AiPanes {
    int question, answer;  // heights in px
    int answer_y;
};

// The question takes only the lines it needs, two at most; five while it is being read. The answer gets the rest.
AiPanes ai_panes(int total, int line, int question_text, bool reading_question);

// A tap on a text takes the knob to it, and another one gives it back. A text that fits whole does not need the knob.
AiPart ai_tap(AiPart now, AiPart tapped, bool fits);

int ai_scroll(int at, int steps, int line, int text, int pane);  // new position after turning the knob
int ai_follow(int progress, int text, int pane);                 // position that follows the voice; progress in %
