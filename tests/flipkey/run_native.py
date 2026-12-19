"""Build and run Flipkey's host-native regression suites.

The suites come from ZeroFIDO (GPL-3.0-or-later) and compile the app sources in
applications/main/u2f against fake Flipper headers in tests/flipkey/native/include.
Needs a host C compiler (WSL or Linux on Windows).
"""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
APP = REPO / "applications" / "main" / "u2f"
NATIVE = HERE / "native"
INCLUDE = NATIVE / "include"
OUT = REPO / "build" / "flipkey_tests"

FLAGS = ["-std=c11", "-Wall", "-Wextra", "-Werror"]


def run(cmd: list[str]) -> None:
    print("+", " ".join(str(c) for c in cmd), flush=True)
    subprocess.run([str(c) for c in cmd], cwd=REPO, check=True)


def build_and_run(cc: str, name: str, extra: list[str], sources: list[Path]) -> None:
    binary = OUT / name
    run([cc, *FLAGS, *extra, "-I", INCLUDE, *sources, "-o", binary])
    run([binary])


def main() -> int:
    cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
    if not cc:
        print("missing host C compiler", file=sys.stderr)
        return 1
    OUT.mkdir(parents=True, exist_ok=True)
    host = ["-DZF_HOST_TEST", "-DZF_RELEASE_DIAGNOSTICS=1", "-I", APP]
    build_and_run(
        cc, "crypto", ["-I", APP / "crypto"],
        [NATIVE / "crypto" / "runner.c", APP / "crypto" / "aes256.c"],
    )
    build_and_run(cc, "protocol", host, [NATIVE / "protocol" / "runner.c"])
    build_and_run(
        cc, "protocol_packed_off", [*host, "-DZF_PACKED_ATTESTATION=0"],
        [NATIVE / "protocol" / "runner.c"],
    )
    build_and_run(cc, "transport_u2f", host, [NATIVE / "transport_u2f" / "runner.c"])
    print("Flipkey native regressions passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
