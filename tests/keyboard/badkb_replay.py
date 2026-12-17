#!/usr/bin/env python3
"""Replay a BadKB script on a real host without a Flipper, to check what its keys do there.

    python badkb_replay.py android Pranks/Android/Rickroll.txt
    python badkb_replay.py windows Pranks/Windows/Volume_Max.txt --skip-media VOLUME_UP
    python badkb_replay.py dry Pranks/iOS/Rickroll.txt

The script is first expanded by the production DuckyScript 3 interpreter (see badkb_tools.py),
so loops, variables and functions run exactly as on the Flipper. Each emitted command is then
sent the closest way the host allows:

* android: through `adb shell input`, as the key codes Android's Generic.kl gives the Flipper's
  HID usages (keyboard keys, and consumer keys such as volume, play/pause, home and back).
* windows: through SendInput, as virtual keys. Typing stops if a terminal, editor or Claude
  window is in front, so a slow or missed shortcut cannot type into the wrong program.

This checks the script's logic, timing and what the host does with each key. It does not check
the Flipper's USB or Bluetooth HID link: run the script from a Flipper for that.
"""
from __future__ import annotations

import argparse
import os
import shlex
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import badkb_tools  # noqa: E402

# Android key codes for the names BadKB knows (Generic.kl / Linux hid-input).
ANDROID_KEYS = {
    "ENTER": "ENTER", "ESC": "ESCAPE", "ESCAPE": "ESCAPE", "TAB": "TAB", "SPACE": "SPACE",
    "BACKSPACE": "DEL", "DELETE": "FORWARD_DEL", "INSERT": "INSERT",
    "UP": "DPAD_UP", "UPARROW": "DPAD_UP", "DOWN": "DPAD_DOWN", "DOWNARROW": "DPAD_DOWN",
    "LEFT": "DPAD_LEFT", "LEFTARROW": "DPAD_LEFT", "RIGHT": "DPAD_RIGHT", "RIGHTARROW": "DPAD_RIGHT",
    "HOME": "MOVE_HOME", "END": "MOVE_END", "PAGEUP": "PAGE_UP", "PAGEDOWN": "PAGE_DOWN",
    "PRINTSCREEN": "SYSRQ", "CAPSLOCK": "CAPS_LOCK", "NUMLOCK": "NUM_LOCK",
    "SCROLLLOCK": "SCROLL_LOCK", "PAUSE": "BREAK", "BREAK": "BREAK", "MENU": "MENU", "APP": "MENU",
    **{f"F{n}": f"F{n}" for n in range(1, 13)},
}
ANDROID_MODIFIERS = {"CTRL": "CTRL_LEFT", "CONTROL": "CTRL_LEFT", "SHIFT": "SHIFT_LEFT",
                     "ALT": "ALT_LEFT", "GUI": "META_LEFT", "WINDOWS": "META_LEFT"}
ANDROID_MEDIA = {
    "POWER": "POWER", "SLEEP": "SLEEP", "LOGOFF": "PROFILE_SWITCH", "HOME": "HOME", "BACK": "BACK",
    "FORWARD": "FORWARD", "REFRESH": "REFRESH", "SNAPSHOT": "SCREENSHOT", "PLAY": "MEDIA_PLAY",
    "PAUSE": "MEDIA_PAUSE", "PLAY_PAUSE": "MEDIA_PLAY_PAUSE", "NEXT_TRACK": "MEDIA_NEXT",
    "PREV_TRACK": "MEDIA_PREVIOUS", "STOP": "MEDIA_STOP", "EJECT": "MEDIA_EJECT",
    "MUTE": "VOLUME_MUTE", "VOLUME_UP": "VOLUME_UP", "VOLUME_DOWN": "VOLUME_DOWN",
    "BRIGHT_UP": "BRIGHTNESS_UP", "BRIGHT_DOWN": "BRIGHTNESS_DOWN",
}
ANDROID_CHARS = {
    " ": "SPACE", ".": "PERIOD", ",": "COMMA", "/": "SLASH", "-": "MINUS", "=": "EQUALS",
    ";": "SEMICOLON", "'": "APOSTROPHE", "[": "LEFT_BRACKET", "]": "RIGHT_BRACKET",
    "\\": "BACKSLASH", "`": "GRAVE",
}


def android_char_key(char: str) -> str:
    if char.isalpha():
        return char.upper()
    if char.isdigit():
        return char
    if char in ANDROID_CHARS:
        return ANDROID_CHARS[char]
    raise ValueError(f"no Android key for {char!r}")


class Android:
    """One persistent `adb shell`, so each key costs only the `input` command itself."""

    def __init__(self, adb: str, serial: str | None) -> None:
        cmd = [adb, *(["-s", serial] if serial else []), "shell"]
        self.shell = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                      stderr=subprocess.STDOUT, text=True, bufsize=1)

    def run(self, command: str) -> None:
        assert self.shell.stdin and self.shell.stdout
        self.shell.stdin.write(f"{command}; echo __badkb_done__\n")
        self.shell.stdin.flush()
        while True:
            line = self.shell.stdout.readline()
            if not line:
                raise RuntimeError("adb shell closed")
            if "__badkb_done__" in line:
                return
            if line.strip():
                print(f"     adb: {line.rstrip()}")

    def key(self, line: badkb_tools.KeyLine) -> None:
        mods = [ANDROID_MODIFIERS[m] for m in line.modifiers]
        if not line.key:
            keys = mods
        else:
            key = ANDROID_KEYS.get(line.key) or android_char_key(line.key)
            keys = [*mods, key]
        if len(keys) == 1:
            self.run(f"input keyevent KEYCODE_{keys[0]}")
        else:
            self.run("input keycombination -t 60 " + " ".join(f"KEYCODE_{k}" for k in keys))

    def media(self, name: str) -> None:
        self.run(f"input keyevent KEYCODE_{ANDROID_MEDIA[name]}")

    def text(self, text: str) -> None:
        if text:
            # `input text` turns %s into a space; quote everything else for the device shell
            self.run("input text " + shlex.quote(text.replace("%", "%%").replace(" ", "%s")))

    def mouse(self, command: str) -> None:
        print(f"     skipped on Android: {command}")

    def hold(self, line) -> None:
        raise RuntimeError("HOLD/RELEASE are not replayed on Android")

    release = hold

    def close(self) -> None:
        if self.shell.stdin:
            self.shell.stdin.close()
        self.shell.wait(timeout=10)


class Windows:
    """SendInput from this process. Refuses to type into terminals, editors or Claude."""

    GUARDED = {"claude.exe", "windowsterminal.exe", "openconsole.exe", "conhost.exe",
               "powershell.exe", "pwsh.exe", "cmd.exe", "code.exe", "devenv.exe", "wsl.exe",
               "bash.exe", "mintty.exe"}
    VK = {
        "ENTER": 0x0D, "ESC": 0x1B, "ESCAPE": 0x1B, "TAB": 0x09, "SPACE": 0x20,
        "BACKSPACE": 0x08, "DELETE": 0x2E, "INSERT": 0x2D, "UP": 0x26, "UPARROW": 0x26,
        "DOWN": 0x28, "DOWNARROW": 0x28, "LEFT": 0x25, "LEFTARROW": 0x25, "RIGHT": 0x27,
        "RIGHTARROW": 0x27, "HOME": 0x24, "END": 0x23, "PAGEUP": 0x21, "PAGEDOWN": 0x22,
        "PRINTSCREEN": 0x2C, "CAPSLOCK": 0x14, "NUMLOCK": 0x90, "SCROLLLOCK": 0x91,
        "PAUSE": 0x13, "BREAK": 0x13, "MENU": 0x5D, "APP": 0x5D,
        **{f"F{n}": 0x6F + n for n in range(1, 25)},
    }
    MODIFIER_VK = {"CTRL": 0xA2, "CONTROL": 0xA2, "SHIFT": 0xA0, "ALT": 0xA4, "GUI": 0x5B,
                   "WINDOWS": 0x5B}
    MEDIA_VK = {"VOLUME_UP": 0xAF, "VOLUME_DOWN": 0xAE, "MUTE": 0xAD, "NEXT_TRACK": 0xB0,
                "PREV_TRACK": 0xB1, "STOP": 0xB2, "PLAY_PAUSE": 0xB3, "PLAY": 0xB3,
                "PAUSE": 0xB3, "BACK": 0xA6, "FORWARD": 0xA7, "REFRESH": 0xA8, "HOME": 0xAC}
    EXTENDED = {0x2D, 0x2E, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x5B, 0x5D, 0x2C,
                0x90}

    def __init__(self) -> None:
        import ctypes
        from ctypes import wintypes

        self.held: list[int] = []

        self.ctypes = ctypes
        user32 = ctypes.WinDLL("user32", use_last_error=True)
        self.user32 = user32
        self.kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

        class KEYBDINPUT(ctypes.Structure):
            _fields_ = [("wVk", wintypes.WORD), ("wScan", wintypes.WORD),
                        ("dwFlags", wintypes.DWORD), ("time", wintypes.DWORD),
                        ("dwExtraInfo", ctypes.c_size_t)]

        class MOUSEINPUT(ctypes.Structure):
            _fields_ = [("dx", wintypes.LONG), ("dy", wintypes.LONG),
                        ("mouseData", wintypes.DWORD), ("dwFlags", wintypes.DWORD),
                        ("time", wintypes.DWORD), ("dwExtraInfo", ctypes.c_size_t)]

        class _U(ctypes.Union):
            _fields_ = [("ki", KEYBDINPUT), ("mi", MOUSEINPUT),
                        ("pad", ctypes.c_byte * 32)]

        class INPUT(ctypes.Structure):
            _fields_ = [("type", wintypes.DWORD), ("u", _U)]

        self.KEYBDINPUT, self.MOUSEINPUT, self.INPUT, self.U = KEYBDINPUT, MOUSEINPUT, INPUT, _U
        user32.SendInput.argtypes = (wintypes.UINT, ctypes.POINTER(INPUT), ctypes.c_int)
        user32.VkKeyScanW.argtypes = (wintypes.WCHAR,)
        user32.VkKeyScanW.restype = ctypes.c_short

    # -- focus guard -------------------------------------------------------------------
    def foreground(self) -> tuple[str, str]:
        ctypes = self.ctypes
        hwnd = self.user32.GetForegroundWindow()
        pid = ctypes.c_ulong()
        self.user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        title = ctypes.create_unicode_buffer(256)
        self.user32.GetWindowTextW(hwnd, title, 256)
        handle = self.kernel32.OpenProcess(0x1000, False, pid.value)
        name = ""
        if handle:
            buf = ctypes.create_unicode_buffer(512)
            size = ctypes.c_ulong(512)
            if self.kernel32.QueryFullProcessImageNameW(handle, 0, buf, ctypes.byref(size)):
                name = os.path.basename(buf.value).lower()
            self.kernel32.CloseHandle(handle)
        return name, title.value

    def guard(self, what: str) -> None:
        name, title = self.foreground()
        if name in self.GUARDED:
            raise RuntimeError(f"stopped before {what}: {name} ({title!r}) is in front")

    # -- input -------------------------------------------------------------------------
    def _send(self, *inputs) -> None:
        array = (self.INPUT * len(inputs))(*inputs)
        if self.user32.SendInput(len(inputs), array, self.ctypes.sizeof(self.INPUT)) != len(inputs):
            raise RuntimeError(f"SendInput failed ({self.ctypes.get_last_error()}); is the PC locked?")

    def _vk(self, vk: int, up: bool) -> object:
        flags = (0x0002 if up else 0) | (0x0001 if vk in self.EXTENDED or 0xA6 <= vk <= 0xB7 else 0)
        # Fill in the hardware scan code too: some system shortcuts look at it
        scan = self.user32.MapVirtualKeyW(vk, 0) & 0xFF
        if vk == 0x2C:
            scan = 0x37  # Print Screen
        return self.INPUT(type=1, u=self.U(ki=self.KEYBDINPUT(wVk=vk, wScan=scan, dwFlags=flags)))

    def _tap(self, vks: list[int]) -> None:
        self._send(*[self._vk(v, False) for v in vks], *[self._vk(v, True) for v in reversed(vks)])
        time.sleep(0.02)

    def key(self, line: badkb_tools.KeyLine) -> None:
        vks = [self.MODIFIER_VK[m] for m in line.modifiers]
        if line.key:
            vk = self.VK.get(line.key)
            if vk is None:
                scan = self.user32.VkKeyScanW(line.key.lower())
                if scan == -1:
                    raise RuntimeError(f"no key for {line.key!r} on this layout")
                vk = scan & 0xFF
            vks.append(vk)
        only_gui = vks and vks[0] == 0x5B
        alt_tab = vks == [0x09] and 0xA4 in self.held  # switching windows types nothing
        if not only_gui and not alt_tab:
            self.guard(f"key {line}")
        self._tap(vks)

    def _vk_of(self, line: badkb_tools.KeyLine) -> list[int]:
        vks = [self.MODIFIER_VK[m] for m in line.modifiers]
        if line.key in self.MODIFIER_VK:
            vks.append(self.MODIFIER_VK[line.key])
        elif line.key:
            vks.append(self.VK.get(line.key) or self.user32.VkKeyScanW(line.key.lower()) & 0xFF)
        return vks

    def hold(self, line: badkb_tools.KeyLine) -> None:
        for vk in self._vk_of(line):
            self._send(self._vk(vk, False))
            self.held.append(vk)

    def release(self, line: badkb_tools.KeyLine) -> None:
        for vk in self._vk_of(line):
            self._send(self._vk(vk, True))
            if vk in self.held:
                self.held.remove(vk)

    def media(self, name: str) -> None:
        vk = self.MEDIA_VK.get(name)
        if vk is None:
            print(f"     no Windows virtual key for MEDIA {name}; skipped")
            return
        self._tap([vk])

    def text(self, text: str) -> None:
        if not text:
            return
        self.guard("typing")
        ki = self.U
        for char in text:
            if char == "\n":
                self._tap([0x0D])
                continue
            # Real key presses, like the Flipper's HID keyboard, so page shortcuts see them
            scan = self.user32.VkKeyScanW(char)
            if scan != -1:
                state = (scan >> 8) & 0xFF
                mods = [vk for bit, vk in ((1, 0xA0), (2, 0xA2), (4, 0xA4)) if state & bit]
                self._tap([*mods, scan & 0xFF])
                continue
            down = self.INPUT(type=1, u=ki(ki=self.KEYBDINPUT(wScan=ord(char), dwFlags=0x0004)))
            up = self.INPUT(type=1, u=ki(ki=self.KEYBDINPUT(wScan=ord(char), dwFlags=0x0006)))
            self._send(down, up)
            time.sleep(0.004)

    def mouse(self, command: str) -> None:
        word, _, arg = command.partition(" ")
        mi = self.U
        if word in ("MOUSEMOVE", "MOUSE_MOVE"):
            x, y = (int(v) for v in arg.split())
            self._send(self.INPUT(type=0, u=mi(mi=self.MOUSEINPUT(dx=x, dy=y, dwFlags=0x0001))))
        elif word in ("MOUSESCROLL", "MOUSE_SCROLL"):
            self._send(self.INPUT(type=0, u=mi(mi=self.MOUSEINPUT(
                mouseData=(-int(arg) * 120) & 0xFFFFFFFF, dwFlags=0x0800))))
        else:
            flags = {"LEFT": (0x02, 0x04), "RIGHT": (0x08, 0x10)}.get(
                word.replace("_", "").replace("CLICK", ""), (0x20, 0x40))
            self.guard(command)
            for f in flags:
                self._send(self.INPUT(type=0, u=mi(mi=self.MOUSEINPUT(dwFlags=f))))

    def close(self) -> None:
        for vk in self.held:  # never leave a key stuck down
            self._send(self._vk(vk, True))
        self.held.clear()


class Dry:
    def key(self, line):
        print(f"     key {'+'.join([*line.modifiers, line.key or ''])}")

    def media(self, name):
        print(f"     media {name}")

    def text(self, text):
        print(f"     type {text!r}")

    def mouse(self, command):
        print(f"     mouse {command}")

    def hold(self, line):
        print(f"     hold {'+'.join([*line.modifiers, line.key])}")

    def release(self, line):
        print(f"     release {'+'.join([*line.modifiers, line.key])}")

    def close(self):
        pass


def replay(host, commands: list[str], skip_media: set[str], speed: float) -> None:
    default_delay = 0
    string_delay = 0
    previous = None
    for command in commands:
        word, _, arg = command.partition(" ")
        if word == "REPEAT":
            todo = [previous] * int(arg)
        else:
            todo = [command]
        for item in todo:
            if item is None:
                continue
            word, _, arg = item.partition(" ")
            wait = 0
            if word == "DELAY":
                wait = int(arg)
            elif word in ("DEFAULT_DELAY", "DEFAULTDELAY"):
                default_delay = int(arg)
            elif word in ("STRINGDELAY", "STRING_DELAY", "DEFAULT_STRING_DELAY", "DEFAULTSTRINGDELAY"):
                string_delay = int(arg)
            elif word in ("STRING", "STRINGLN"):
                if string_delay and isinstance(host, Windows):
                    for char in arg:
                        host.text(char)
                        time.sleep(string_delay / 1000 / speed)
                else:
                    host.text(arg)
                if word == "STRINGLN":
                    host.key(badkb_tools.KeyLine([], "ENTER"))
            elif word in ("HOLD", "RELEASE"):
                line = badkb_tools.parse_key_line(arg)
                if not line:
                    raise RuntimeError(f"cannot replay {item!r}")
                (host.hold if word == "HOLD" else host.release)(line)
            elif word == "MEDIA":
                if arg in skip_media:
                    print(f"     skipped MEDIA {arg} (--skip-media)")
                else:
                    host.media(arg)
            elif word in ("MOUSEMOVE", "MOUSE_MOVE", "MOUSESCROLL", "MOUSE_SCROLL") or item in badkb_tools.MOUSE:
                host.mouse(item)
            elif item in ("RELEASE_ALL", "MOMENTUM_RESTART") or word in (
                    "REM", "ID", "BT_ID", "BLE_ID", "LED_R", "LED_G", "LED_OFF", "DUCKY_LANG",
                    "WAIT_FOR_BUTTON_PRESS", "SAVE_HOST_KEYBOARD_LOCK_STATE",
                    "RESTORE_HOST_KEYBOARD_LOCK_STATE"):
                print(f"     (no host action) {item}")
            else:
                line = badkb_tools.parse_key_line(item)
                if not line:
                    raise RuntimeError(f"cannot replay {item!r}")
                host.key(line)
            if word not in ("DEFAULT_DELAY", "DEFAULTDELAY"):
                wait += default_delay
            if wait:
                time.sleep(wait / 1000 / speed)
            if word != "REPEAT":
                previous = item


def default_adb() -> str:
    if os.environ.get("ADB"):
        return os.environ["ADB"]
    sdk = Path(os.environ.get("LOCALAPPDATA", "")) / "Android/Sdk/platform-tools/adb.exe"
    return shutil.which("adb") or (str(sdk) if sdk.exists() else "adb")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("host", choices=("android", "windows", "dry"))
    parser.add_argument("script", help="path, or a path under resources/badusb")
    parser.add_argument("--skip-media", default="", help="comma-separated MEDIA keys to leave out")
    parser.add_argument("--adb", default=default_adb())
    parser.add_argument("--serial")
    parser.add_argument("--speed", type=float, default=1.0, help="divide every delay by this")
    args = parser.parse_args()

    path = Path(args.script)
    if not path.exists():
        path = badkb_tools.SCRIPTS / args.script
    runner = badkb_tools.Runner()
    try:
        commands, problems = badkb_tools.check_script(runner, path, random=True)
    finally:
        runner.close()
    if problems:
        print("script problems:\n  " + "\n  ".join(problems))
        return 2
    host = {"android": lambda: Android(args.adb, args.serial), "windows": Windows, "dry": Dry}[args.host]()
    print(f"replaying {path.name}: {len(commands)} commands on {args.host}")
    try:
        replay(host, commands, {m for m in args.skip_media.split(",") if m}, args.speed)
    except RuntimeError as error:
        print(f"STOPPED: {error}")
        return 1
    finally:
        host.close()
    print("done")
    return 0


if __name__ == "__main__":
    sys.exit(main())
