#!/usr/bin/env python3
"""Drive a USB-connected Flipper's CLI to push and run a BadKB script.

Used to test the prank library on a phone paired to the Flipper over
Bluetooth while the Flipper itself stays plugged into a PC for control.

    python flipper_cli.py COM5 cmd "storage list /ext/badusb"
    python flipper_cli.py COM5 push local.txt /ext/badusb/Pranks/iOS/x.txt
    python flipper_cli.py COM5 run /ext/badusb/Pranks/iOS/x.txt
    python flipper_cli.py COM5 key ok short

`run` opens BadBT with the script, waits, then presses OK to start it.
Keep BadBT in Bluetooth mode: in USB mode the keys go to the PC instead.
"""

import argparse
import sys
import time

import serial

PROMPT = b"\r\n>: "


class Flipper:
    def __init__(self, port):
        self.s = serial.Serial(port, 230400, timeout=0.2)
        self.s.write(b"\r")
        self.read_until_prompt(5)

    def read_until_prompt(self, timeout=10):
        data = b""
        end = time.time() + timeout
        while time.time() < end:
            data += self.s.read(4096)
            if data.endswith(PROMPT):
                return data[: -len(PROMPT)]
        raise TimeoutError(data.decode(errors="replace"))

    def cmd(self, line, timeout=10):
        self.s.write(line.encode() + b"\r")
        out = self.read_until_prompt(timeout).decode(errors="replace")
        # Drop the echoed command line.
        return out.split("\r\n", 1)[1] if "\r\n" in out else ""

    def close_app(self):
        if "is running" in self.cmd("loader info"):
            self.cmd("loader close")
            # Closing BadBT can re-enumerate USB, dropping the serial port for a moment
            self.reconnect()

    def reconnect(self, timeout=20):
        port = self.s.port
        try:
            self.s.close()
        except serial.SerialException:
            pass
        time.sleep(3)
        end = time.time() + timeout
        while True:
            try:
                self.s = serial.Serial(port, 230400, timeout=0.2)
                self.s.write(b"\r")
                self.read_until_prompt(5)
                return
            except (serial.SerialException, TimeoutError):
                if time.time() > end:
                    raise
                time.sleep(1)

    def push(self, local, remote):
        # BadBT keeps its script open; writing that file while it is open
        # blocks the CLI, so close the app first.
        self.close_app()
        data = open(local, "rb").read()
        folder = remote.rsplit("/", 1)[0]
        self.cmd(f'storage mkdir "{folder}"')
        self.cmd(f'storage remove "{remote}"')
        self.s.write(f'storage write_chunk "{remote}" {len(data)}\r'.encode())
        ready = b""
        end = time.time() + 5
        while b"Ready" not in ready and time.time() < end:
            ready += self.s.read(256)
        if b"Ready" not in ready:
            raise RuntimeError(ready.decode(errors="replace"))
        self.s.write(data)
        self.read_until_prompt()
        import hashlib

        md5 = self.cmd(f'storage md5 "{remote}"').strip()
        if md5 != hashlib.md5(data).hexdigest():
            raise RuntimeError(f"{remote}: md5 mismatch after upload")

    def pull(self, remote):
        """Read a file byte for byte; checked against the Flipper's own MD5."""
        import hashlib
        import re

        # Small chunks: the Flipper allocates the whole chunk at once
        chunk = 2048
        self.s.write(f'storage read_chunks "{remote}" {chunk}\r'.encode())
        head = b""
        end = time.time() + 10
        while time.time() < end and not re.search(rb"Size: (\d+)\r\n", head):
            head += self.s.read(1)
        size = int(re.search(rb"Size: (\d+)\r\n", head).group(1))
        data = b""
        while len(data) < size:
            ready = b""
            end = time.time() + 10
            while not ready.endswith(b"Ready?\r\n") and time.time() < end:
                ready += self.s.read(1)
            self.s.write(b" ")
            want = min(chunk, size - len(data))
            part = b""
            end = time.time() + 10
            while len(part) < want and time.time() < end:
                part += self.s.read(want - len(part))
            if len(part) < want:
                raise TimeoutError(f"{remote}: short read")
            data += part
        self.read_until_prompt()
        md5 = self.cmd(f'storage md5 "{remote}"').strip()
        if hashlib.md5(data).hexdigest() != md5:
            raise RuntimeError(f"{remote}: md5 mismatch")
        return data

    def key(self, key, kind="short"):
        self.cmd(f"input send {key} {kind}")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("port")
    sub = p.add_subparsers(dest="action", required=True)
    c = sub.add_parser("cmd")
    c.add_argument("line")
    c = sub.add_parser("push")
    c.add_argument("local")
    c.add_argument("remote")
    c = sub.add_parser("run")
    c.add_argument("remote")
    c.add_argument("--app", default="/ext/apps/Tools/bad_kb.fap")
    c.add_argument("--wait", type=float, default=3)
    c = sub.add_parser("key")
    c.add_argument("key")
    c.add_argument("kind", nargs="?", default="short")
    a = p.parse_args()

    f = Flipper(a.port)
    if a.action == "cmd":
        print(f.cmd(a.line, timeout=30))
    elif a.action == "push":
        f.push(a.local, a.remote)
        print("pushed", a.remote)
    elif a.action == "key":
        f.key(a.key, a.kind)
    elif a.action == "run":
        # Pressing OK before the phone reconnects arms the script: it starts
        # as soon as the connection comes up (BadUsbStateWillRun).
        f.close_app()
        print(f.cmd(f'loader open "{a.app}" "{a.remote}"'))
        time.sleep(a.wait)
        f.key("ok")
        print("started", a.remote)
    return 0


if __name__ == "__main__":
    sys.exit(main())
