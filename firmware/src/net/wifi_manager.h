#pragma once
#include <time.h>

#include <string>
#include <vector>

#include "status_line.h"
#include "wifi_list.h"

// Wi-Fi in a task on core 0. Reads /pipboy/config/wifi.txt, stores the networks in NVS (namespace
// "wifi") and tries them by priority, 10 s each; without the file it uses the ones in NVS. If the network drops, it
// starts again from the first. With TIMEZONE in settings.txt it sets the clock over NTP.
// Call after storage_begin().
bool wifi_begin();
bool wifi_connected();

// Reads the configuration files again and reconnects.
void wifi_reload();

// Choosing a network on the knob. The task does the work; these only leave the request or read the result.
enum class WifiJoin { Idle, Trying, Done, NotSaved, BadPassword, NotFound, Failed };
void wifi_scan();
bool wifi_scanning();
std::vector<WifiFound> wifi_found();     // result of the last scan
std::vector<std::string> wifi_saved();   // names of the stored networks
std::string wifi_current();              // name of the connected one, or ""
void wifi_join(const WifiNetwork& network);        // tries it and stores it, first in the list, only if it connects
void wifi_join_saved(const std::string& ssid);     // the same with its stored password
WifiJoin wifi_join_state();
void wifi_forget(const std::string& ssid);

// These can be called from any task.
WifiState wifi_state();
int wifi_rssi();            // signal in dBm; 0 without a network
bool local_now(struct tm& t);  // local time; false if still unknown
void clock_from_phone(long long epoch, int seconds_east);  // only used for what NTP and TIMEZONE do not give
std::string clock_text();  // "HH:MM", or "" if there is no time yet
