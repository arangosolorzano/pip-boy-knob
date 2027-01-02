#pragma once
#include <string>

// Updates the knob over Wi-Fi, only when asked to. The new firmware is downloaded whole to PSRAM, checked against the
// signature and written to the program slot that is not in use; if it does not manage to start, the old one comes back.
enum class UpdatePhase { Idle, Checking, Latest, Available, Downloading, Installing, Restarting, Failed };

void update_begin();
void update_check();
void update_install();  // only from Available
UpdatePhase update_phase();
int update_percent();
std::string update_version();  // the one offered, or ""
void update_keep_this();       // this firmware works: it stays. Call it from a task with its stack in internal memory
