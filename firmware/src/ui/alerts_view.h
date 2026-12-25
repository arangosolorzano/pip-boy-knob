#pragma once
#include "phone/chronos_link.h"

// ALERTS tab: history of phone notifications, Samsung reminders that went off included. It only lives in
// memory: these are private messages and are lost on power-off.
void alerts_view_begin();  // after shell_begin()
void alerts_view_add(const PhoneAlert& alert);
