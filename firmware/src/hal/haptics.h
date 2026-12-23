#pragma once
#include <Wire.h>

// Vibration motor with a DRV2605 (0x5A) on the I2C bus shared with the touch controller.
// Pass the Wire already opened by touch_begin(): no second bus is created.
bool haptics_begin(TwoWire& wire);

// Short click (effect 24, "Sharp Tick 1"). Does nothing if the DRV2605 did not answer at boot.
void haptics_tick();

// Long vibration for phone alerts (effect 47, "Buzz 1").
void haptics_alert();
