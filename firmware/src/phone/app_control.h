#pragma once
#include <string>

#include "app_link.h"

// What our Android app can see and change on the knob. The phone task leaves the requests; what touches the screen is
// done in the UI task.
void app_control_begin();                                                // after shell_begin()
bool app_control_setting(const std::string& name, const std::string& value, bool& ok);  // false: not one of these
AppMessage app_control_state();
AppMessage app_control_stations();
AppMessage app_control_update();
AppMessage app_control_week();    // drinks and steps of 7 days
uint32_t app_control_week_changes();
uint32_t app_control_changes();  // grows when something of the above changes, so that the app hears of it

bool quiet_hours_now();  // notices only go to the history
