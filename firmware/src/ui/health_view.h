#pragma once
// HEALTH tab: today's counters (water, coffee, beer) and a chart of the last 7 days. Stored in NVS.
void health_view_begin();  // after shell_begin()
void health_view_save();  // stores recent changes now instead of a few seconds later; from the UI task
