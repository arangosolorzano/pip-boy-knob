#pragma once
#include <stdint.h>

#include <string>

#include "health_log.h"

// HEALTH tab: today's counters (water, coffee, beer) and a chart of the last 7 days. Stored in NVS.
void health_view_begin();  // after shell_begin()
void health_view_add(HealthItem item, int delta);  // from the UI task
uint32_t health_view_changes();                    // grows when what follows may have changed
std::string health_view_week();                    // HealthLog::week_text(), empty while the day is not known; from the UI task
void health_view_save();  // stores recent changes now instead of a few seconds later; from the UI task
