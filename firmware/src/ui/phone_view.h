#pragma once

// What comes from the phone: alerts, RADIO › PHONE (music) and MAP › NAV (navigation).
// Call after shell_begin(); it updates itself from the LVGL task.
void phone_view_begin();
