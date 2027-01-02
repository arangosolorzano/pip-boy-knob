#pragma once
#include <string>

#include "app_link.h"
#include "gemini_live.h"

// Conversation by voice with an AI, straight over Wi-Fi: the microphone goes up, the answer comes back spoken and in
// text. Its own task does everything; the functions can be called from any task and do not block.
// Waiting: the answer is over and the microphone is off, but the service still remembers the conversation.
enum class AiState { Off, Connecting, Listening, Speaking, Waiting };

void ai_talk_begin();
void ai_talk_tap();   // asks one question; while listening or speaking, it stops that
void ai_talk_stop();  // ends the conversation; it also ends by itself after a while without questions
AiState ai_talk_state();
AiError ai_talk_error();  // why the last conversation ended; None if it ended normally
void ai_talk_text(std::string& heard, std::string& said);  // of the current exchange, ready for our fonts
uint32_t ai_talk_exchange();  // changes when a new exchange replaces the texts
void ai_talk_sample();        // puts a long made-up exchange on screen, to test it without talking
// Finished exchanges, waiting in memory for the phone to store them.
uint32_t ai_talk_next_chat();                       // 0 if there is none
bool ai_talk_chat(uint32_t id, AppMessage& out);    // fills it in; false if it is no longer there
void ai_talk_chat_kept(uint32_t id);                // the phone has it
int ai_talk_progress();  // how much of the answer has been played, in %

// The key lives in NVS, unencrypted, like the Wi-Fi passwords. Not from a task with its stack in PSRAM.
bool ai_talk_set_key(const std::string& key);
bool ai_talk_has_key();
