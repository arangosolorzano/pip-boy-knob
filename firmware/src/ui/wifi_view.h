#pragma once

// Wi-Fi networks: list, password and connection. Opened from STAT > SYSTEM > WI-FI. Only from the UI task.
void wifi_view_begin();
void wifi_view_show();
bool wifi_view_open();  // any of its screens, keyboard included
