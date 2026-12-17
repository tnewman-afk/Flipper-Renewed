"""The bundled IR remote library (fbt IR_LIBRARY=1) must package and load on the Flipper:
paths within the updater's 100-character limit, plain ASCII names, IR file headers, LF endings."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LIBRARY = ROOT / "applications/main/infrared/library"
SD_ROOT = "infrared/repo/"
NAME_MAX = 100  # scripts/update.py RESOURCE_ENTRY_NAME_MAX_LENGTH
HEADER = [b"Filetype: IR signals file", b"Version: 1"]

problems = []
paths = set()
files = sorted(p for p in LIBRARY.rglob("*") if p.is_file())
for path in files:
    rel = path.relative_to(LIBRARY).as_posix()
    sd = SD_ROOT + rel
    if len(sd) > NAME_MAX:
        problems.append(f"{sd}: {len(sd)} characters, the updater takes {NAME_MAX}")
    if not rel.isascii() or any(c in rel for c in ':*?"<>|\\'):
        problems.append(f"{rel}: name the SD card or packager may refuse")
    if rel.casefold() in paths:
        problems.append(f"{rel}: duplicate path on a case-insensitive SD card")
    paths.add(rel.casefold())
    if path.suffix != ".ir":
        problems.append(f"{rel}: not an .ir file")
        continue
    data = path.read_bytes()
    fields = [line for line in data.splitlines() if line and not line.startswith(b"#")]
    if fields[:2] != HEADER:
        problems.append(f"{rel}: Saved Remotes requires an IR signals file at version 1")
    if b"\r\n" in data:
        problems.append(f"{rel}: CRLF line endings")

categories = {p.name for p in LIBRARY.iterdir() if p.is_dir()}
if len(files) < 2000 or len(categories) < 40:
    problems.append(f"library looks incomplete: {len(files)} files in {len(categories)} categories")

if problems:
    print("\n".join(problems))
    sys.exit(1)
print(f"IR library: {len(files)} remotes in {len(categories)} categories package cleanly")
