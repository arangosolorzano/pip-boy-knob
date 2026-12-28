# Drives the knob from the PC over the serial port: gestures, knob, screenshots and FPS (see src/debug_remote.cpp).
# Usage (with PlatformIO's Python, which includes pyserial):
#   python firmware\tools\remote.py <steps...>
# Each step is a string of keys (l r u d h t b c i j m e k g y z x a v f + - n q), "shot:PATH.png" to save a screenshot, "tap:X,Y", "wait:SECONDS" or
# "fps:SECONDS" to keep turning the knob and show the FPS the board reports.
import re
import struct
import sys
import time
import zlib

import serial
import serial.tools.list_ports

sys.stdout.reconfigure(line_buffering=True, encoding="utf-8")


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
            s.write(b"p")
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


def fps(s, secs):
    end = time.time() + secs
    i = 0
    s.timeout = 0.03
    buf = b""
    while time.time() < end:
        s.write(b"+" if (i // 9) % 2 == 0 else b"-")  # there and back through the list
        i += 1
        buf += s.read(4096)
    s.timeout = 0.5
    for line in buf.decode(errors="replace").splitlines():
        if "fps=" in line:
            print(line)


if __name__ == "__main__":
    port = open_port()
    for step in sys.argv[1:]:
        if step.startswith("shot:"):
            shot(port, step[5:])
        elif step.startswith("fps:"):
            fps(port, float(step[4:]))
        elif step.startswith("tap:"):  # tap:X,Y
            port.write(b"T" + step[4:].encode() + b"\n")
            time.sleep(0.25)
        elif step.startswith("wait:"):
            time.sleep(float(step[5:]))
        else:
            for key in step:
                port.write(key.encode())
                time.sleep(0.12)
