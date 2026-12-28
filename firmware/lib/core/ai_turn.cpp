#include "ai_turn.h"

void AiTurn::ask() {
    waiting_ = tail_ = false;
    stale_ = open_;
}

void AiTurn::rest() {
    waiting_ = true;
    tail_ = open_ && !stale_;
}

bool AiTurn::message(bool answer, bool done) {
    open_ |= answer;
    if (!done) return false;
    const bool ours = open_ && !stale_ && !waiting_;
    open_ = stale_ = tail_ = false;
    return ours;
}
