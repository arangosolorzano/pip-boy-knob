#pragma once
#include "pc_stats.h"

// Figures sent by pc/pipboy_pc.py over the local network. No task of its own: call it a few times per second.
bool pc_link_poll(PcStats& out);  // true if new figures arrived
