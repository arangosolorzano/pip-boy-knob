#pragma once
#include <string>

enum class WifiState { NoConfig, Connecting, Offline, Connected };

// Own icons in the font_icons_20 font (tools/make_icons.py), in UTF-8.
#define ICON_BT "\xEE\x80\x80"
#define ICON_BT_OFF "\xEE\x80\x81"
#define ICON_USB "\xEE\x80\x82"
#define ICON_USB_OFF "\xEE\x80\x83"
#define ICON_WIFI_1 "\xEE\x80\x84"
#define ICON_WIFI_2 "\xEE\x80\x85"
#define ICON_WIFI_3 "\xEE\x80\x86"
#define ICON_WIFI_4 "\xEE\x80\x87"
#define ICON_WIFI_OFF "\xEE\x80\x88"
#define ICON_LOCK "\xEE\x80\x89"
#define ICON_DELETE "\xEE\x80\x8A"
#define ICON_SHIFT "\xEE\x80\x8B"
#define ICON_SHIFT_LOCK "\xEE\x80\x8C"
// In font_media_36.
#define ICON_PREV "\xEE\x80\x90"
#define ICON_PLAY "\xEE\x80\x91"
#define ICON_PAUSE "\xEE\x80\x92"
#define ICON_NEXT "\xEE\x80\x93"
#define ICON_PLAY_PAUSE "\xEE\x80\x94"

// Left part of the arc: USB (struck through, with the battery %, when there is no cable) and Bluetooth (struck through with nobody connected).
std::string status_left(bool usb, int battery_percent, bool bluetooth);

// Who is connected over Bluetooth, for STAT > SYSTEM: the icon does not tell the phone from the PC.
std::string bluetooth_summary(bool phone, bool pc);

const char* wifi_icon(int rssi);  // bars for a signal in dBm

// Right part: card (only if missing), Wi-Fi bars from the signal in dBm (struck through without a network) and time ("" if unknown).
std::string status_right(bool sd_ok, bool wifi, int rssi, const std::string& time);
