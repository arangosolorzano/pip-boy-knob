#pragma once
#include <stddef.h>
#include <stdint.h>

#include <string>

// What was said to the AI, until the phone has it. It is never written to flash, and without a phone the oldest goes.
// The memory belongs to somebody else, because it has to be PSRAM. No locks.
class ChatQueue {
public:
    static constexpr size_t kQuestion = 1000, kAnswer = 2800;  // together, they fit in one message of app_link.h
    struct Chat {
        uint32_t id;
        long long time;  // seconds since 1970; 0 if the time was not known
        char question[kQuestion], answer[kAnswer];
    };

    ChatQueue(Chat* memory, size_t capacity) : chats_(memory), capacity_(capacity) {}
    void add(long long time, const std::string& question, const std::string& answer);
    const Chat* front() const { return size_ ? &chats_[head_] : nullptr; }
    void kept(uint32_t id);  // the phone has stored it
    void clear();

private:
    void drop();
    Chat* chats_;
    size_t capacity_, head_ = 0, size_ = 0;
    uint32_t last_id_ = 0;
};
