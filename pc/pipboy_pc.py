"""Sends this computer's load, memory and network figures to the Pip-Boy knob once per second.

Usage: python pipboy_pc.py             (Ctrl+C or closing the window stops it)
       python pipboy_pc.py --install   (starts it with Windows, without a window, and now)
       python pipboy_pc.py --remove    (no longer starts it with Windows)

Windows only, Python 3.8 or later, nothing to install. The knob is found by itself on the local network and
answers every message. Nothing leaves that network. GPU figures need an NVIDIA card.
"""
import ctypes
import os
import select
import socket
import subprocess
import sys
import time
import winreg
from ctypes import wintypes

PORT = 45818
KEYS = ("cpu", "cput", "ram", "ramt", "gpu", "gput", "vram", "vramt", "down", "up")
LOST_S = 5.0  # without answers for this long, search again
ANSWER = b"PIPKNOB1"
RUN_KEY = r"Software\Microsoft\Windows\CurrentVersion\Run"  # of this user; Task Manager lists it
RUN_NAME = "PipBoyKnob"
ADDRESS_FILE = os.path.join(os.environ.get("LOCALAPPDATA", ""), RUN_NAME, "knob.txt")
SEARCH_S = 0.25  # between searches


def build_message(values):
    known = ["%s=%d" % (k, round(values[k])) for k in KEYS if values.get(k) is not None]
    return ("PIPPC1 " + " ".join(known)).encode("ascii")


class Rate:
    """kB/s out of a 32-bit byte counter that goes back to 0 every 4 GB."""

    def __init__(self):
        self.last = None

    def update(self, count, now):
        last, self.last = self.last, (count, now)
        if last is None or now <= last[1]:
            return None
        return ((count - last[0]) % 2**32) / (now - last[1]) / 1000


class MemoryStatus(ctypes.Structure):
    _fields_ = [("length", wintypes.DWORD), ("load", wintypes.DWORD)] + [
        (n, ctypes.c_ulonglong)
        for n in ("total", "available", "page_total", "page_available", "virtual_total", "virtual_available", "extended")
    ]


class InterfaceRow(ctypes.Structure):  # MIB_IFROW
    _fields_ = [
        ("name", wintypes.WCHAR * 256), ("index", wintypes.DWORD), ("type", wintypes.DWORD), ("mtu", wintypes.DWORD),
        ("speed", wintypes.DWORD), ("address_len", wintypes.DWORD), ("address", ctypes.c_ubyte * 8),
        ("admin", wintypes.DWORD), ("status", wintypes.DWORD), ("last_change", wintypes.DWORD),
        ("in_bytes", wintypes.DWORD), ("in_unicast", wintypes.DWORD), ("in_other", wintypes.DWORD),
        ("in_discards", wintypes.DWORD), ("in_errors", wintypes.DWORD), ("in_unknown", wintypes.DWORD),
        ("out_bytes", wintypes.DWORD), ("out_unicast", wintypes.DWORD), ("out_other", wintypes.DWORD),
        ("out_discards", wintypes.DWORD), ("out_errors", wintypes.DWORD), ("out_queue", wintypes.DWORD),
        ("description_len", wintypes.DWORD), ("description", ctypes.c_ubyte * 256),
    ]


class Pair(ctypes.Structure):  # nvmlUtilization_t
    _fields_ = [("gpu", ctypes.c_uint), ("memory", ctypes.c_uint)]


class GpuMemory(ctypes.Structure):  # nvmlMemory_t
    _fields_ = [("total", ctypes.c_ulonglong), ("free", ctypes.c_ulonglong), ("used", ctypes.c_ulonglong)]


class Nvidia:
    def __init__(self):
        self.lib, self.card = None, ctypes.c_void_p()
        try:
            lib = ctypes.WinDLL("nvml.dll")
            if lib.nvmlInit_v2() == 0 and lib.nvmlDeviceGetHandleByIndex_v2(0, ctypes.byref(self.card)) == 0:
                self.lib = lib
        except (OSError, AttributeError):
            pass  # no NVIDIA card or driver

    def read(self):
        out = {}
        if not self.lib:
            return out
        load, temp, mem = Pair(), ctypes.c_uint(), GpuMemory()
        if self.lib.nvmlDeviceGetUtilizationRates(self.card, ctypes.byref(load)) == 0:
            out["gpu"] = load.gpu
        if self.lib.nvmlDeviceGetTemperature(self.card, 0, ctypes.byref(temp)) == 0:
            out["gput"] = temp.value
        if self.lib.nvmlDeviceGetMemoryInfo(self.card, ctypes.byref(mem)) == 0:
            out["vram"], out["vramt"] = mem.used / 2**20, mem.total / 2**20
        return out


class Readings:
    def __init__(self):
        self.kernel = ctypes.WinDLL("kernel32")
        self.ip = ctypes.WinDLL("iphlpapi")
        self.nvidia = Nvidia()
        self.cpu_last = None
        self.interface, self.down, self.up = None, Rate(), Rate()

    def cpu(self):
        t = [wintypes.FILETIME() for _ in range(3)]
        if not self.kernel.GetSystemTimes(*map(ctypes.byref, t)):
            return None
        idle, kernel, user = ((x.dwHighDateTime << 32) + x.dwLowDateTime for x in t)
        last, self.cpu_last = self.cpu_last, (idle, kernel + user)  # kernel time includes the idle time
        if last is None or self.cpu_last[1] <= last[1]:
            return None
        return max(0, min(100, 100 * (1 - (idle - last[0]) / (self.cpu_last[1] - last[1]))))

    def memory(self):
        m = MemoryStatus()
        m.length = ctypes.sizeof(m)
        if not self.kernel.GlobalMemoryStatusEx(ctypes.byref(m)):
            return {}
        return {"ram": (m.total - m.available) / 2**20, "ramt": m.total / 2**20}

    def network(self):
        """Only the adapter that leads to the internet: virtual ones would count the same bytes twice."""
        index = wintypes.DWORD()
        # Asks Windows for the route to a public address; nothing is sent there.
        if self.ip.GetBestInterface(int.from_bytes(socket.inet_aton("1.1.1.1"), "little"), ctypes.byref(index)):
            return {}
        row = InterfaceRow()
        row.index = index.value
        if self.ip.GetIfEntry(ctypes.byref(row)):
            return {}
        if index.value != self.interface:
            self.interface, self.down, self.up = index.value, Rate(), Rate()
        now = time.monotonic()
        return {"down": self.down.update(row.in_bytes, now), "up": self.up.update(row.out_bytes, now)}

    def read(self):
        return {"cpu": self.cpu(), **self.memory(), **self.network(), **self.nvidia.read()}


def local_addresses():
    try:
        return [a for a in socket.gethostbyname_ex(socket.gethostname())[2] if not a.startswith("127.")]
    except OSError:
        return []


def load_address(path=ADDRESS_FILE):
    """Where the knob was last time, or None."""
    try:
        with open(path) as f:
            address = f.read(64).strip()
        socket.inet_aton(address)
        return address
    except (OSError, ValueError):
        return None


def save_address(path, address):
    try:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write(address)
    except OSError:
        pass  # only a shortcut for the next time


class KnobLink:
    """Broadcasts through every adapter until the knob answers; then talks only to it.

    Wi-Fi does not repeat a lost broadcast: half of them were lost in a test, up to ten in a row. Direct messages
    are repeated, so the last known address is also tried.
    """

    def __init__(self, addresses, port=PORT, search="255.255.255.255", last=None):
        self.port, self.search, self.last = port, search, last
        self.knob, self.via, self.heard = None, None, 0.0
        self.sockets = []
        for a in addresses:
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            try:
                s.bind((a, 0))
            except OSError:
                s.close()
                continue
            s.setblocking(False)
            self.sockets.append(s)

    def send(self, message, now):
        if self.knob and now - self.heard > LOST_S:
            self.knob = None
        targets = [self.knob] if self.knob else [t for t in (self.last, self.search) if t]
        for s in [self.via] if self.knob else self.sockets:
            for target in targets:
                try:
                    s.sendto(message, (target, self.port))
                except OSError:
                    pass  # adapter without a network right now

    def listen(self, seconds, now):
        """Waits that long for answers."""
        end = time.monotonic() + seconds
        while True:
            left = end - time.monotonic()
            if left <= 0:
                return
            if not self.sockets:
                time.sleep(left)
                return
            for s in select.select(self.sockets, [], [], left)[0]:
                try:
                    data, who = s.recvfrom(256)
                except OSError:
                    continue  # Windows reports here that the other side rejected a message
                if data == ANSWER:
                    self.knob, self.via, self.heard = who[0], s, now
                    self.last = who[0]

    def close(self):
        for s in self.sockets:
            s.close()


def startup_command(python, script):
    return '"%s" "%s"' % (os.path.join(os.path.dirname(python), "pythonw.exe"), script)


def only_one(name=RUN_NAME):
    """Keep what it returns while running; None if another copy already is."""
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateMutexW.restype = wintypes.HANDLE
    handle = kernel.CreateMutexW(None, False, "Local\\" + name)
    if ctypes.get_last_error() == 183:  # ERROR_ALREADY_EXISTS
        kernel.CloseHandle(wintypes.HANDLE(handle))
        return None
    return handle


def install():
    command = startup_command(sys.executable, os.path.abspath(__file__))
    with winreg.CreateKey(winreg.HKEY_CURRENT_USER, RUN_KEY) as key:
        winreg.SetValueEx(key, RUN_NAME, 0, winreg.REG_SZ, command)
    subprocess.Popen(command, close_fds=True)
    print("Done: it is running, and will start with Windows. Look at STAT > COMPUTER on the knob.")


def remove():
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, RUN_KEY, 0, winreg.KEY_SET_VALUE) as key:
            winreg.DeleteValue(key, RUN_NAME)
    except FileNotFoundError:
        pass
    print("Done: it will not start with Windows. The copy running now stops when you sign out.")


def show(line):
    print("\r" + line.ljust(78)[:78], end="", flush=True)


def main():
    running = only_one()
    if not running:
        sys.exit("It is already running.")
    readings = Readings()
    addresses = local_addresses()
    saved = load_address()
    link = KnobLink(addresses, last=saved)
    print("Pip-Boy knob: computer figures. Close this window or press Ctrl+C to stop.")
    if not readings.nvidia.lib:
        print("No NVIDIA card found: GPU figures will be empty.")
    message = build_message(readings.read())
    next_at = time.monotonic() + 1
    try:
        while True:
            while not link.knob and next_at - time.monotonic() > SEARCH_S:
                link.listen(SEARCH_S, time.monotonic())
                if not link.knob:
                    link.send(message, time.monotonic())
            link.listen(max(0, next_at - time.monotonic()), time.monotonic())
            if link.knob and link.knob != saved:
                saved = link.knob
                save_address(ADDRESS_FILE, saved)
            now = time.monotonic()
            next_at = max(next_at + 1, now)  # after sleeping, do not catch up
            if not link.knob and local_addresses() != addresses:  # changed network
                link.close()
                addresses = local_addresses()
                link = KnobLink(addresses, last=saved)
            message = build_message(readings.read())
            link.send(message, now)
            show(("Connected. " if link.knob else "Looking for the knob... ") + message.decode()[7:])
    except KeyboardInterrupt:
        print()
    finally:
        link.close()


if __name__ == "__main__":
    if sys.platform != "win32":
        sys.exit("This program only works on Windows.")
    if "--install" in sys.argv:
        install()
    elif "--remove" in sys.argv:
        remove()
    else:
        main()
