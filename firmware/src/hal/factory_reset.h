#pragma once

// Back to a knob that knows nobody: clears saved networks, pairings and preferences. Keeps the program, the SD card
// and the HEALTH counters. Done while booting, before anything reads or writes that memory.
void factory_reset_request();  // restarts the board; does not return
void factory_reset_run();      // first thing in setup(): does the job if it was requested
