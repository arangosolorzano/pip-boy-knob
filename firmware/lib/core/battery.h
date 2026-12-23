#pragma once

// Charge percentage of a single-cell LiPo from its resting voltage (mV).
// Piecewise linear curve: 4200→100, 4000→80, 3800→55, 3700→35, 3600→15, 3400→0; clamped to 0–100.
// Battery in this unit: LND 603040, 800 mAh, 3.7 V nominal (4.2 V full).
int battery_percent(int millivolts);

// true if the reading can only be explained by external power (USB): above the 4.2 V of a full cell.
// The percentage is not reliable in that case.
bool battery_on_external_power(int millivolts);
