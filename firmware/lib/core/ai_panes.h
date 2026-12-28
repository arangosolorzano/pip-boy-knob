#pragma once

// How the AI tab shares its space between the question and the answer, and what the knob moves. None: nothing chosen.
enum class AiPart { None, Question, Answer, Volume };

struct AiPanes {
    int question, answer;  // heights in px
    int answer_y;
};

// The question takes only the lines it needs, two at most; five while it is being read. The answer gets the rest.
// frame: what the border and margins of a box add to its text.
AiPanes ai_panes(int total, int line, int frame, int question_text, bool reading_question);

// A tap on a text takes the knob to it, and another one gives it back to the volume, like a tap on either side.
AiPart ai_tap(AiPart now, AiPart tapped);
// What the knob moves. Nothing chosen: the volume, or once the answer is over (resting) the text that does not fit.
AiPart ai_knob(AiPart chosen, bool resting, bool question_fits, bool answer_fits);

int ai_scroll(int at, int steps, int line, int text, int pane);  // new position after turning the knob
int ai_follow(int progress, int text, int pane);                 // position that follows the voice; progress in %
