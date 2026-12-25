#pragma once
#include <string>

#include "stations.h"

// Internet radio over Wi-Fi through the headphone output. One task connects, buffers, decodes MP3 and plays;
// everything here can be called from any task and does not block.
enum class RadioState { Off, NoWifi, Connecting, Playing };

void radio_begin();
void radio_play(int station);  // index in kStations
void radio_stop();
int radio_station();           // -1 when off
RadioState radio_state();
void radio_set_volume(int volume);  // 0 to kRadioMaxVolume
int radio_volume();
bool radio_take_title(std::string& out);  // song title, ready for our fonts; "" on changing station
