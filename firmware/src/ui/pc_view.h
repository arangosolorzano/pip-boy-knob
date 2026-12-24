#pragma once
// Asks "mobile mode or PC mode" when a computer is connected over USB or Bluetooth, and the PC mode screen (volume and media).
void pc_view_begin();  // after shell_begin()
void pc_view_ask();    // asks again on demand: tap on the status arc or on STAT > SYSTEM > BLUETOOTH
