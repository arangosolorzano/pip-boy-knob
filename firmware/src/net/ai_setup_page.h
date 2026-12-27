#pragma once
#include <string>

// Web page on the knob to enter the AI key from a phone or a computer on the same Wi-Fi. It only exists while the setup
// screen is open. It is plain HTTP: the key is protected by the Wi-Fi's own encryption, and the code keeps others out.
bool ai_setup_page_start();
void ai_setup_page_stop();
std::string ai_setup_page_url();   // "http://192.168.1.20"
std::string ai_setup_page_code();  // six digits
bool ai_setup_page_locked();       // too many wrong codes
bool ai_setup_page_take(std::string& key);  // true once, when a valid key arrives
