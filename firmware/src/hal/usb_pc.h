#pragma once
#include <stdint.h>

// PC mode: USB stops being the serial port and becomes a media remote (HID). There is no way back without
// a restart, so restarting always brings back the serial port and firmware upload over USB.
// Off: linking TinyUSB leaves ~28 KB less internal memory and the UI stops refreshing (see HANDOVER.md).
#ifndef PIPBOY_PC_MODE
#define PIPBOY_PC_MODE 0
#endif

enum class PcKey : uint8_t { None, Mute, Previous, Toggle, Next };

bool usb_pc_begin();
bool usb_pc_active();
bool usb_pc_ready();           // the host has recognised the remote
void usb_pc_key(PcKey key);    // these do not block: a dedicated task sends them
void usb_pc_volume(int steps);
void usb_pc_exit();            // restarts in mobile mode
bool usb_pc_just_exited();     // the current boot comes from usb_pc_exit()
