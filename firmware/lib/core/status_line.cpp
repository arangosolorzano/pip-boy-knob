#include "status_line.h"

#include "i18n.h"

std::string status_left(bool usb, int battery_percent, bool bluetooth) {
    const std::string power = usb ? ICON_USB : ICON_USB_OFF " " + std::to_string(battery_percent) + "%";
    return power + "  ·  " + (bluetooth ? ICON_BT : ICON_BT_OFF);
}

std::string bluetooth_summary(bool phone, bool pc) {
    if (!phone) return pc ? "PC" : "NO";
    return std::string(tr(Txt::Phone)) + (pc ? "+PC" : "");
}

const char* wifi_icon(int rssi) {
    return rssi >= -55 ? ICON_WIFI_4 : rssi >= -67 ? ICON_WIFI_3 : rssi >= -75 ? ICON_WIFI_2 : ICON_WIFI_1;
}

std::string status_right(bool sd_ok, bool wifi, int rssi, const std::string& time) {
    std::string out = sd_ok ? "" : std::string(tr(Txt::NoSd)) + "  ·  ";
    out += wifi ? wifi_icon(rssi) : ICON_WIFI_OFF;
    if (!time.empty()) out += "  ·  " + time;
    return out;
}
