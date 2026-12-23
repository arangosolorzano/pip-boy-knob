#pragma once
#include "phone/chronos_link.h"

// ALERTS tab: reminders (stored, and can be marked as done) and alert history, which only
// lives in memory: these are private messages and are lost on power-off.
void alerts_view_begin();  // after shell_begin()
void alerts_view_add(const PhoneAlert& alert);
