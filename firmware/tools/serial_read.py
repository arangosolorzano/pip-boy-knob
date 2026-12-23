# Reads the knob's serial port for N seconds without resetting it.
# Usage (with PlatformIO's Python, which includes pyserial):
#   & "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware\tools\serial_read.py 60
# - Finds the port by Espressif's VID (0x303A); no need to know whether it is COM8.
# - Opens with DTR/RTS set to False: otherwise the S3 may reboot or stay in the bootloader.
# - Writes each line immediately: if the process is killed, the log is not lost.
import sys
import time

import serial
import serial.tools.list_ports

sys.stdout.reconfigure(line_buffering=True)

dur = float(sys.argv[1] if len(sys.argv) > 1 else 5)
s = None
t0 = time.time()
while s is None and time.time() - t0 < 15:
    ports = [p.device for p in serial.tools.list_ports.comports() if p.vid == 0x303A]
    if ports:
        try:
            s = serial.Serial()
            s.port, s.baudrate, s.timeout = ports[0], 115200, 0.5
            s.dtr = False
            s.rts = False
            s.open()
            print("opened", ports[0])
        except Exception:
            s = None
            time.sleep(0.1)
    else:
        time.sleep(0.1)
if s is None:
    print("no port")
    sys.exit(1)
end = time.time() + dur
while time.time() < end:
    try:
        line = s.readline()
    except Exception as e:
        print("read error:", e)
        break
    if line:
        print(line.decode(errors="replace").rstrip())
