#include "chat_queue.h"

#include <string.h>

namespace {
// Copies what fits without leaving half a letter at the end.
void copy(char* to, size_t room, const std::string& text) {
    size_t n = text.size() < room ? text.size() : room - 1;
    if (n < text.size()) {
        while (n > 0 && (static_cast<uint8_t>(text[n]) & 0xC0) == 0x80) --n;
    }
    memcpy(to, text.data(), n);
    to[n] = 0;
}
}  // namespace

void ChatQueue::add(long long time, const std::string& question, const std::string& answer) {
    if (capacity_ == 0 || (question.empty() && answer.empty())) return;
    if (size_ == capacity_) drop();
    Chat& c = chats_[(head_ + size_) % capacity_];
    c.id = ++last_id_;
    c.time = time;
    copy(c.question, kQuestion, question);
    copy(c.answer, kAnswer, answer);
    ++size_;
}

void ChatQueue::kept(uint32_t id) {
    if (size_ && chats_[head_].id == id) drop();
}

void ChatQueue::clear() {
    while (size_) drop();
}

void ChatQueue::drop() {
    memset(&chats_[head_], 0, sizeof(Chat));  // private: it does not stay in memory
    head_ = (head_ + 1) % capacity_;
    --size_;
}
