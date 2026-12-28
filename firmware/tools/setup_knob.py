# Wizard: sets up the knob's Wi-Fi and time over the USB cable, without removing the SD card.
# Usage, in your own terminal (asks for the password without showing it and does not store it on the PC):
#   & "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware\tools\setup_knob.py
# Writes /pipboy/config/wifi.txt and settings.txt to the card. After importing the networks, the knob deletes
# the passwords from the card and keeps them in its internal memory (unencrypted).
import getpass
import sys
import time

from remote import open_port


def posix_tz():
    if time.daylight:
        return input("POSIX time zone (yours has daylight saving time; e.g. CET-1CEST,M3.5.0,M10.5.0/3): ").strip()
    off = -time.timezone  # seconds east of UTC
    sign, off = ("-", off) if off >= 0 else ("+", -off)
    hh, mm = off // 3600, off % 3600 // 60
    rest = "%02d%s" % (hh, ":%02d" % mm if mm else "")
    name = "<%s%02d%s>" % ("+" if sign == "-" else "-", hh, "%02d" % mm if mm else "")
    return name + sign + rest


def ask_place():
    print("Place for the forecast (Enter to skip). It is sent to open-meteo.com rounded to about 1 km.")
    lat = input("  Latitude, e.g. 40.42: ").strip()
    if not lat:
        return ""
    lon = input("  Longitude, e.g. -3.70: ").strip()
    try:
        float(lat), float(lon)
    except ValueError:
        sys.exit("Those are not decimal degrees. Nothing was sent.")
    return "LAT=%s\nLON=%s\nCITY=%s\n" % (lat, lon, input("  Name to show: ").strip())


def ask_network(title, priority):
    ssid = input(title).strip()
    if not ssid:
        return ""
    pw = getpass.getpass("  Password (hidden while typing; empty for an open network): ").strip()
    if pw and not 8 <= len(pw) <= 63:
        sys.exit("The password must be 8 to 63 characters long. Nothing was sent.")
    return "[network]\nSSID=%s\nPASSWORD=%s\nPRIORITY=%d\n\n" % (ssid, pw, priority)


def send(port, kind, text):
    data = text.encode("utf-8")
    port.reset_input_buffer()
    port.write(b"@W%s %d\n" % (kind.encode(), len(data)))
    time.sleep(0.3)  # until the knob starts reading: it only holds 256 bytes, and the rest would be lost
    for at in range(0, len(data), 128):
        port.write(data[at:at + 128])
        time.sleep(0.02)
    end = time.time() + 6
    while time.time() < end:
        line = port.readline().decode(errors="replace").strip()
        if line.startswith("[remote] config"):
            return line.endswith("OK")
    return False


def main():
    only_time = "--time-only" in sys.argv
    nets = ""
    if not only_time:
        print("2.4 GHz networks (the knob cannot see 5 GHz ones).")
        nets = ask_network("Main network (exact name): ", 10)
        if not nets:
            sys.exit("Without a main network there is nothing to set up.")
        nets += ask_network("Second network, e.g. your phone hotspot (Enter to skip): ", 5)
    tz = posix_tz()
    place = ask_place()
    port = open_port()
    if not send(port, "settings", "TIMEZONE=%s\nNTP_SERVER=pool.ntp.org\n" % tz + place):
        sys.exit("The knob could not save settings.txt. Is it switched on, with the card inserted?")
    print("Time zone:", tz)
    if only_time:
        return
    if not send(port, "wifi", "DELETE_AFTER_IMPORT=1\n" + nets):
        sys.exit("The knob could not save wifi.txt.")
    print("Networks sent. Connecting (up to 30 s)...")
    end = time.time() + 30
    while time.time() < end:
        line = port.readline().decode(errors="replace").strip()
        if line.startswith("[wifi] network"):
            print(" ", line)
            if line.endswith("connected"):
                print("Done: the knob is connected.")
                return
    print("Not connected. Check the name, the password and that the network is 2.4 GHz, then try again.")


if __name__ == "__main__":
    main()
