# Drives the knob from the PC over the serial port: gestures, knob, screenshots and FPS (see src/debug_remote.cpp).
# Usage (with PlatformIO's Python, which includes pyserial):
#   python firmware\tools\remote.py <steps...>
# Each step is a string of keys (l r u d h t b c i j m e g y x a f + - n q), "shot:PATH.png" to save a screenshot, "tap:X,Y", "go:TAB,SUBTAB"
# (0 STAT, 1 HEALTH, 2 WEATHER, 3 ALERTS, 4 MAP, 5 RADIO, 6 AI), "app:TYPE|TAG=TEXT|TAG=TEXT" (a message of the Android app), "wait:SECONDS" or
# "fps:SECONDS" to keep turning the knob and show the FPS the board reports. What lasts or records needs its whole name:
# "pcservice:on", "pcservice:off" (the media remote for PCs; restarts the knob), "erase" (holds the button of the RESET page)
# and "mictest" (records 3 seconds and plays them). No step can start an AI conversation: that takes a finger.
import re
import struct
import sys
import time
import zlib

import serial
import serial.tools.list_ports

sys.stdout.reconfigure(line_buffering=True, encoding="utf-8")


KEYS = "lrudhtbcijmegyxaf+-nq"
NAMED = {"pcservice:on": b"pcservice on", "pcservice:off": b"pcservice off", "erase": b"erase", "mictest": b"mictest"}
WITH_VALUE = ("shot:", "fps:", "tap:", "go:", "app:", "wait:")


def send(s, command):
    s.write(b"@" + command + b"\n")  # the knob ignores anything else


def open_port():
    end = time.time() + 15
    while time.time() < end:
        for p in serial.tools.list_ports.comports():
            if p.vid == 0x303A:
                try:
                    s = serial.Serial()
                    s.port, s.baudrate, s.timeout = p.device, 115200, 0.5
                    s.dtr = s.rts = False  # otherwise the S3 may reboot
                    s.open()
                    return s
                except serial.SerialException:
                    pass
        time.sleep(0.2)
    sys.exit("no port")


def save_png(path, w, h, data):
    raw = bytearray()
    px = struct.unpack("<%dH" % (w * h), data)
    for y in range(h):
        raw.append(0)
        for c in px[y * w:(y + 1) * w]:
            raw += bytes(((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(bytes(raw))) + chunk(b"IEND", b""))


def shot(s, path):
    s.reset_input_buffer()
    end = time.time() + 15
    asked = 0.0
    while time.time() < end:
        if time.time() - asked > 4:  # if the board was booting, the previous request was lost
            send(s, b"p")
            asked = time.time()
        m = re.match(rb"SNAP (\d+) (\d+)\n", s.readline())
        if m:
            w, h = int(m[1]), int(m[2])
            data = b""
            limit = time.time() + 3  # USB sometimes drops bytes: stop here and ask for another one
            while len(data) < w * h * 2 and time.time() < limit:
                data += s.read(w * h * 2 - len(data))
            if len(data) == w * h * 2:
                save_png(path, w, h, data)
                print("saved", path)
                return
            asked = 0.0
    sys.exit("snapshot failed")


def app_message(s, kind, fields):
    """As the Android app would send it (docs/android-app.md), piece by piece, waiting for each one to be taken."""
    body = b"".join(bytes([tag]) + len(v).to_bytes(2, "little") + v for tag, v in fields)
    for at in range(0, max(1, len(body)), 90):
        piece = bytes([kind | (0x80 if at + 90 < len(body) else 0)]) + body[at:at + 90]
        send(s, b"A" + b"".join(bytes([48 + (b >> 4), 48 + (b & 15)]) for b in piece))
        end = time.time() + 3
        while time.time() < end:
            line = s.readline()
            if b"[remote] app OK" in line:
                break
            if b"[remote] app FAILED" in line:
                sys.exit("app message FAILED")
        else:
            sys.exit("no answer to the app message")


def fps(s, secs):
    end = time.time() + secs
    i = 0
    s.timeout = 0.03
    buf = b""
    while time.time() < end:
        send(s, b"+" if (i // 9) % 2 == 0 else b"-")  # there and back through the list
        i += 1
        buf += s.read(4096)
    s.timeout = 0.5
    for line in buf.decode(errors="replace").splitlines():
        if "fps=" in line:
            print(line)


if __name__ == "__main__":
    for step in sys.argv[1:]:  # all of them before sending any
        if step not in NAMED and not step.startswith(WITH_VALUE) and step.strip(KEYS):
            sys.exit("unknown step: " + step)
    port = open_port()
    for step in sys.argv[1:]:
        if step in NAMED:
            send(port, NAMED[step])
            time.sleep(0.25)
        elif step.startswith("shot:"):
            shot(port, step[5:])
        elif step.startswith("fps:"):
            fps(port, float(step[4:]))
        elif step.startswith("tap:"):  # tap:X,Y
            send(port, b"T" + step[4:].encode())
            time.sleep(0.25)
        elif step.startswith("go:"):
            send(port, b"G" + step[3:].encode())
            time.sleep(0.4)
        elif step.startswith("app:"):  # "|" separates the fields: the texts may have commas
            kind, *fields = step[4:].split("|")
            app_message(port, int(kind), [(int(t), v.encode()) for t, v in (f.split("=", 1) for f in fields)])
        elif step.startswith("wait:"):
            time.sleep(float(step[5:]))
        else:
            for key in step:
                send(port, key.encode())
                time.sleep(0.12)
