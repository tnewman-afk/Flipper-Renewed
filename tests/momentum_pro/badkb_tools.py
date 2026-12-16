#!/usr/bin/env python3
"""Expand and check bundled BadKB scripts with the production DuckyScript 3 interpreter.

The interpreter (helpers/ducky3.c) turns a script into the stream of commands BadKB executes.
This module builds the same host runner that test_ducky3.py uses, runs a script through it and
checks every emitted command against the key, media and command tables in the C sources, the
same way ducky3_adapter.c decides between a command, a key line and an error.

On Windows the runner is built and run inside WSL, because the project has no native host gcc.
"""
from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HELPERS = ROOT / "applications/main/bad_usb/helpers"
SCRIPTS = ROOT / "applications/main/bad_usb/resources/badusb"
RUNNER_C = ROOT / "tests/momentum_pro/ducky3_runner.c"

ON_WINDOWS = os.name == "nt"


def _wsl_path(path: Path) -> str:
    drive, rest = str(path.resolve()).split(":", 1)
    return f"/mnt/{drive.lower()}{rest.replace(os.sep, '/')}"


class Runner:
    """Builds ducky3_runner once and expands scripts with it."""

    def __init__(self) -> None:
        if ON_WINDOWS:
            if not shutil.which("wsl"):
                raise RuntimeError("Windows needs WSL with gcc to build the DuckyScript 3 runner")
            self.binary = "/tmp/badkb-ducky3-runner"
            self.prefix = ["wsl", "-e"]
            source = [_wsl_path(HELPERS / "ducky3.c"), _wsl_path(RUNNER_C)]
            include = _wsl_path(HELPERS)
            self._temp = None
        else:
            self._temp = tempfile.TemporaryDirectory()
            self.binary = str(Path(self._temp.name) / "ducky3-runner")
            self.prefix = []
            source = [str(HELPERS / "ducky3.c"), str(RUNNER_C)]
            include = str(HELPERS)
        subprocess.run(
            [*self.prefix, "gcc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-I", include,
             *source, "-o", self.binary],
            check=True,
        )

    def expand(self, text: str, random: bool = False) -> tuple[int, list[str], str]:
        """Return (exit status, emitted commands, stderr). Status 0 is success.
        random=True gives real random numbers instead of the tests' fixed value."""
        env = ["env", "DUCKY3_RANDOM=1"] if random else []
        if random and not self.prefix:
            env = []
            os.environ["DUCKY3_RANDOM"] = "1"
        result = subprocess.run(
            [*self.prefix, *env, self.binary], input=text.encode(), capture_output=True, timeout=30
        )
        os.environ.pop("DUCKY3_RANDOM", None)
        lines = result.stdout.decode(errors="replace").splitlines()
        return result.returncode, lines, result.stderr.decode(errors="replace").strip()

    def close(self) -> None:
        if self._temp:
            self._temp.cleanup()


def _names(source: str, table: str) -> set[str]:
    block = re.search(r"\b" + table + r"\[\]\s*=\s*\{(.*?)\n\};", source, re.S)
    if not block:
        raise RuntimeError(f"table {table} not found")
    return set(re.findall(r'\{\s*"([A-Z0-9_]+)"', block.group(1)))


_KEYCODES = (HELPERS / "ducky_script_keycodes.c").read_text()
MODIFIERS = _names(_KEYCODES, "ducky_modifier_keys")
KEYS = _names(_KEYCODES, "ducky_keys")
MEDIA = _names(_KEYCODES, "ducky_media_keys")
MOUSE = _names(_KEYCODES, "ducky_mouse_keys")
COMMANDS = _names((HELPERS / "ducky_script_commands.c").read_text(), "ducky_commands")
EXTENDED = {"RELEASE_ALL", "MOMENTUM_RESTART", "INJECT_MOD", "LED_R", "LED_G", "LED_OFF",
            "SAVE_HOST_KEYBOARD_LOCK_STATE", "RESTORE_HOST_KEYBOARD_LOCK_STATE"}
WAITS = {f"WAIT_FOR_{k}_{m}" for k in ("CAPS", "NUM", "SCROLL") for m in ("ON", "OFF", "CHANGE")}


@dataclass
class KeyLine:
    modifiers: list[str]
    key: str  # a key name, a single character, or "" for modifiers alone


def parse_key_line(line: str) -> KeyLine | None:
    """Mirror valid_key_line()/ducky_parse_line(): modifiers joined by spaces or hyphens,
    then one named key or one character. None means BadKB would reject the line."""
    rest = line
    modifiers: list[str] = []
    while True:
        for name in sorted(MODIFIERS, key=len, reverse=True):
            if rest.startswith(name) and (len(rest) == len(name) or rest[len(name)] in " -"):
                modifiers.append(name)
                rest = rest[len(name):]
                if rest[:1] in (" ", "-"):
                    rest = rest[1:]
                break
        else:
            break
    if not rest:
        return KeyLine(modifiers, "") if modifiers else None
    if len(rest) == 1:
        return KeyLine(modifiers, rest)
    if rest in KEYS:
        return KeyLine(modifiers, rest)
    return None


def _number(text: str, signed: bool = False) -> bool:
    return bool(re.fullmatch(r"-?\d+" if signed else r"\d+", text))


def check_command(line: str, usb_only_ok: bool = True) -> str | None:
    """Return an error message, or None when BadKB accepts the emitted command."""
    word, _, arg = line.partition(" ")
    if line in EXTENDED or word == "INJECT_MOD":
        if word == "INJECT_MOD" and arg and arg not in MODIFIERS:
            return f"unknown modifier {arg}"
        return None
    if line in WAITS:
        return None if usb_only_ok else "lock-key waits need USB"
    if word in COMMANDS:
        if word in ("DELAY", "DEFAULT_DELAY", "DEFAULTDELAY", "STRINGDELAY", "STRING_DELAY",
                    "DEFAULT_STRING_DELAY", "DEFAULTSTRINGDELAY", "REPEAT") and not _number(arg):
            return f"{word} needs a number, got {arg!r}"
        if word in ("DELAY", "REPEAT") and int(arg) == 0:
            return f"{word} 0 is an error in BadKB"
        if word == "MEDIA" and arg not in MEDIA:
            return f"unknown media key {arg!r}"
        if word in ("HOLD", "RELEASE") and arg not in MOUSE and not parse_key_line(arg):
            return f"unknown key {arg!r}"
        if word == "GLOBE" and not parse_key_line(arg):
            return f"unknown key {arg!r}"
        if word in ("MOUSEMOVE", "MOUSE_MOVE"):
            parts = arg.split(" ")
            if len(parts) != 2 or not all(_number(p, True) for p in parts):
                return "MOUSE_MOVE needs two numbers"
            if any(abs(int(p)) > 127 for p in parts):
                return "MOUSE_MOVE values must be -127..127 (larger values wrap around)"
        if word in ("MOUSESCROLL", "MOUSE_SCROLL") and not (_number(arg, True) and abs(int(arg)) <= 127):
            return "MOUSE_SCROLL needs a number from -127 to 127"
        if word in ("STRING", "STRINGLN"):
            bad = sorted({c for c in arg if not (32 <= ord(c) < 127)})
            if bad:
                return f"characters outside the keyboard layouts: {bad!r}"
        return None
    if line in MOUSE:
        return None
    if parse_key_line(line):
        return None
    return f"unknown command {line!r}"


def check_script(runner: Runner, path: Path, random: bool = False) -> tuple[list[str], list[str]]:
    """Expand a script and return (commands, problems)."""
    text = path.read_text(encoding="utf-8")
    problems: list[str] = []
    lines = text.splitlines()
    marker = next((i for i, l in enumerate(lines[:2]) if l.strip() == "REM DUCKY3"), None)
    if marker is None:
        problems.append("missing REM DUCKY3 on line 1 or 2")
    for number, raw in enumerate(lines, 1):
        if len(raw.encode()) > 1023:
            problems.append(f"line {number} is longer than 1023 bytes")
    status, commands, error = runner.expand(text, random)
    if status == 3:
        problems.append("did not finish within 100000 steps (unbounded loop?)")
    elif status != 0:
        problems.append(f"interpreter error: {error}")
    for command in commands:
        problem = check_command(command)
        if problem:
            problems.append(problem)
    return commands, problems


def bundled_scripts(folder: str = "Pranks") -> list[Path]:
    return sorted((SCRIPTS / folder).rglob("*.txt"))


def main(argv: list[str]) -> int:
    paths = [Path(a) for a in argv] or bundled_scripts()
    runner = Runner()
    failed = 0
    try:
        for path in paths:
            commands, problems = check_script(runner, path)
            name = path.relative_to(SCRIPTS) if path.is_relative_to(SCRIPTS) else path
            if problems:
                failed += 1
                print(f"FAIL {name}")
                for p in problems:
                    print(f"     {p}")
            else:
                print(f"ok   {name} ({len(commands)} commands)")
    finally:
        runner.close()
    print(f"{len(paths) - failed}/{len(paths)} scripts passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
