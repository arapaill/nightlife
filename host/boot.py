#!/usr/bin/env python3
"""boot.py <image.itb>: load an image into the UNO Q's RAM over serial and USB. Never writes to storage.

Power the board up after starting this, or let it reset a running Linux with --reset.
If another terminal already holds the port and logs to a file, pass that file with --log.
"""
import argparse
import os
import re
import subprocess
import sys
import termios
import time


class Console:
    def __init__(self, tty, log):
        self.fd = os.open(tty, os.O_RDWR | os.O_NOCTTY)
        if not log:
            attr = termios.tcgetattr(self.fd)
            attr[0] = attr[1] = attr[3] = 0
            attr[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
            attr[4] = attr[5] = termios.B115200
            attr[6][termios.VMIN], attr[6][termios.VTIME] = 0, 1
            termios.tcsetattr(self.fd, termios.TCSANOW, attr)
        self.log = open(log, "rb") if log else None
        if self.log:
            self.log.seek(0, os.SEEK_END)

    def read(self):
        data = self.log.read() if self.log else os.read(self.fd, 4096)
        if self.log and not data:
            time.sleep(0.05)
        sys.stdout.write(data.decode("latin1").replace("\r", ""))
        sys.stdout.flush()
        return data

    def send(self, text):
        os.write(self.fd, text.encode())

    def wait(self, pattern, seconds):
        seen, end = b"", time.time() + seconds
        while time.time() < end:
            seen += self.read()
            if re.search(pattern, seen):
                return
        sys.exit(f"\nboot.py: no {pattern!r} after {seconds} s")

    def sysrq(self, key):
        termios.tcsendbreak(self.fd, 0)
        time.sleep(0.3)
        self.send(key)
        time.sleep(1.5)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    p.add_argument("image")
    p.add_argument("--tty", default="/dev/ttyUSB0")
    p.add_argument("--log", help="read the console from this file instead of the port")
    p.add_argument("--reset", action="store_true", help="sync, remount read-only and reset Linux first")
    p.add_argument("--wait", type=int, default=120, help="seconds to wait for U-Boot")
    p.add_argument("--follow", type=int, default=0, help="stop after this many seconds, 0 = Ctrl-C")
    a = p.parse_args()
    if not os.path.isfile(a.image):
        sys.exit(f"no such image: {a.image}")

    con = Console(a.tty, a.log)
    if a.reset:
        for key in "sub":
            con.sysrq(key)
    con.wait(rb"Hit <SPACE>", a.wait)
    for _ in range(5):
        con.send(" ")
        time.sleep(0.1)
    con.wait(rb"=> ", 5)
    con.send("\x03")
    time.sleep(0.3)
    con.send("run fastboot\r")
    subprocess.run(["fastboot", "stage", a.image], check=True, timeout=60)
    # The board drops USB while it answers, so a failure here means nothing.
    try:
        subprocess.run(["fastboot", "continue"], timeout=5)
    except subprocess.TimeoutExpired:
        pass
    time.sleep(1)
    con.send("bootm $fastboot_addr_r\r")
    con.wait(rb"== NIGHTLIFE", 30)
    end = time.time() + a.follow
    try:
        while not a.follow or time.time() < end:
            con.read()
    except KeyboardInterrupt:
        print()


main()
