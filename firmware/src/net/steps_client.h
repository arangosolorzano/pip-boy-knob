#pragma once
#include <vector>

#include "steps_feed.h"

// Asks Google Health for the daily steps, over Wi-Fi and by itself. Without an account it does nothing.
enum class StepsState { NoAccount, Ready, Refused };  // Refused: Google no longer accepts the sign-in
void steps_client_begin();
bool steps_client_set_account(const StepsAccount& account);  // saved in the knob, unencrypted. From the UI task
void steps_client_refresh();                                 // now, instead of waiting for the next time
StepsState steps_client_state();
bool steps_client_take(std::vector<DaySteps>& days);  // true once per answer
