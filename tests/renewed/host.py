"""Exercise production C on a host, substituting only the RTOS and hardware boundary."""
import glob
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def compiler():
    """$RENEWED_HOST_CC, gcc or clang on PATH, or the clang in Unity's Emscripten toolchain."""
    found = [os.environ.get("RENEWED_HOST_CC"), shutil.which("gcc"), shutil.which("clang")]
    found += sorted(glob.glob(
        r"C:\Program Files\Unity\Hub\Editor\*\Editor\Data\PlaybackEngines\WebGLSupport"
        r"\BuildTools\Emscripten\llvm\clang.exe"), reverse=True)
    for candidate in found:
        if candidate and Path(candidate).exists():
            return candidate
    raise SystemExit("No host C compiler: set RENEWED_HOST_CC")


def section(path, start, stop):
    text = (ROOT / path).read_text(encoding="utf-8")
    begin = text.index(start)
    return text[begin:text.index(stop, begin)]


def exercise(source, *files, includes=()):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "runner.c"
        path.write_text(source, encoding="utf-8")
        exe = path.with_suffix(".exe" if os.name == "nt" else "")
        flags = (["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
                 if os.environ.get("SANITIZE") else [])
        if os.name == "nt":
            flags += ["-D_CRT_SECURE_NO_WARNINGS"]
        subprocess.run([compiler(), "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror",
                        *flags, "-I", str(ROOT), *("-I" + str(ROOT / d) for d in includes), str(path),
                        *(str(ROOT / f) for f in files), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True, timeout=30)
