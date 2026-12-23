#pragma once

// Battery through the ADC on pins::BAT_ADC (GPIO 6), with a ×2 divider as in the factory firmware.
// Calibrated reading (analogReadMilliVolts), average of several samples. Only useful as a charge
// level without USB: with USB it reads ~4.44 V, more than a full cell (docs/hardware-notes.md).
int power_battery_mv();

// true if a USB host is connected to the S3 (connector in the "S3" orientation). With the cable flipped
// the board is powered but the S3 sees no host: returns false.
bool power_on_usb();
