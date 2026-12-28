#pragma once

// Which messages of the service belong to what the user is doing. Each question needs a tap: what arrives between
// questions (noise taken for one) must not touch the answer on screen, nor the rest of a stopped answer be heard later.
class AiTurn {
public:
    void ask();   // the user starts a question
    void rest();  // the answer has been heard, or was stopped: waiting for the next tap

    bool voice() const { return !waiting_ && !stale_; }
    bool question() const { return !waiting_; }
    bool text() const { return waiting_ ? tail_ : !stale_; }  // the rest of a stopped answer can still be read

    // After each message: whether it brought part of an answer and whether it closed it. True if the answer to the
    // current question is complete.
    bool message(bool answer, bool done);

private:
    bool waiting_ = true, open_ = false;  // open_: an answer has started and not finished
    bool stale_ = false, tail_ = false;
};
