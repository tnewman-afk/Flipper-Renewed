"""Render Flipper screens on the host with the firmware's own canvas, fonts and icons.

The GUI sources (canvas, elements, icons, u8g2, the compiled icon set from build/icons)
are compiled unchanged against small RTOS/HAL stand-ins in stubs/ and host_shim.c.
Scenes are C files that use HOST_SCENE(name, states); every state becomes a PNG.

    python tests/renewed/gui/render.py --scenes tests/renewed/gui/scenes --out OUT

Needs a host C compiler: $RENEWED_HOST_CC, clang or gcc on PATH, or the clang that ships
with Unity's Emscripten toolchain (it targets x86-64 Windows with the MSVC runtime).
Run ./fbt once first so build/icons/assets_icons.c exists.
"""
import argparse
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]

FIRMWARE_SOURCES = [
    "applications/services/gui/canvas.c",
    "applications/services/gui/elements.c",
    "applications/services/gui/icon.c",
    "applications/services/gui/icon_animation.c",
    "tests/renewed/gui/host_compress.c",
    "lib/heatshrink/heatshrink_decoder.c",
    "lib/heatshrink/heatshrink_encoder.c",
    "furi/core/string.c",
    "lib/datetime/datetime.c",
    "build/icons/assets_icons.c",
] + sorted(
    str(Path(p).relative_to(ROOT)).replace("\\", "/")
    for p in glob.glob(str(ROOT / "lib/u8g2/*.c"))
) + sorted(
    str(Path(p).relative_to(ROOT)).replace("\\", "/")
    for p in glob.glob(str(ROOT / "lib/uzlib/src/*.c"))
)

INCLUDES = [
    HERE / "stubs",
    HERE,
    ROOT / "applications/services",
    ROOT / "applications",
    ROOT / "furi",
    ROOT / "lib",
    ROOT / "lib/mlib",
    ROOT / "lib/u8g2",
    ROOT / "build/icons",
    ROOT,
]

LCD = {"lcd": ((255, 130, 0), (0, 0, 0)), "mono": ((255, 255, 255), (0, 0, 0))}


def find_compiler():
    candidates = [os.environ.get("RENEWED_HOST_CC"), shutil.which("clang"), shutil.which("gcc")]
    unity = glob.glob(
        r"C:\Program Files\Unity\Hub\Editor\*\Editor\Data\PlaybackEngines\WebGLSupport"
        r"\BuildTools\Emscripten\llvm\clang.exe"
    )
    candidates += sorted(unity, reverse=True)
    for candidate in candidates:
        if candidate and Path(candidate).exists():
            return candidate
    sys.exit("No host C compiler: set RENEWED_HOST_CC")


def harness_mtime():
    """Newest stub or harness header: changing one must rebuild everything that may include it."""
    files = list((HERE / "stubs").rglob("*.h")) + list(HERE.glob("*.h"))
    return max(f.stat().st_mtime for f in files)


def compile_object(cc, source, obj, defines):
    newest = max(Path(source).stat().st_mtime, harness_mtime())
    if obj.exists() and obj.stat().st_mtime > newest:
        return
    obj.parent.mkdir(parents=True, exist_ok=True)
    args = [cc, "-std=gnu11", "-O1", "-g0", "-w", "-fno-strict-aliasing", "-mno-ms-bitfields",
            "-Wno-error=incompatible-pointer-types", "-Wno-error=implicit-function-declaration",
            "-Wno-error=int-conversion",
            "-include", str(HERE / "stubs" / "host_prelude.h"), "-c", str(source), "-o", str(obj)]
    args += ["-D" + d for d in defines]
    args += ["-I" + str(i) for i in INCLUDES]
    if os.name == "nt":
        args += ["-D_CRT_SECURE_NO_WARNINGS"]
    subprocess.run(args, check=True)


def write_png(path, pixels, width, height, scale, palette):
    off, on = LCD[palette]
    rows = []
    for y in range(height * scale):
        row = bytearray([0])
        sy = y // scale
        for x in range(width):
            color = on if pixels[sy][x] else off
            row += bytes(color) * scale
        rows.append(bytes(row))
    raw = b"".join(rows)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width * scale, height * scale, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    Path(path).write_bytes(png)


def decode(buffer):
    """u8g2 full buffer: 8 pages of 128 bytes, each byte a column of 8 pixels, LSB on top."""
    return [[(buffer[(y // 8) * 128 + x] >> (y % 8)) & 1 for x in range(128)] for y in range(64)]


def sheet(path, frames, scale, palette, columns):
    gap = 2 * scale
    count = len(frames)
    columns = min(columns, count)
    rows = (count + columns - 1) // columns
    width = columns * 128 * scale + (columns + 1) * gap
    height = rows * 64 * scale + (rows + 1) * gap
    canvas = [[(120, 120, 120)] * width for _ in range(height)]
    off, on = LCD[palette]
    for i, pixels in enumerate(frames):
        ox = gap + (i % columns) * (128 * scale + gap)
        oy = gap + (i // columns) * (64 * scale + gap)
        for y in range(64 * scale):
            line = canvas[oy + y]
            src = pixels[y // scale]
            for x in range(128 * scale):
                line[ox + x] = on if src[x // scale] else off
    raw = b"".join(b"\x00" + b"".join(bytes(c) for c in line) for line in canvas)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    Path(path).write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--scenes", nargs="+", default=[str(HERE / "scenes")], help="scene .c files or folders")
    parser.add_argument("--extra", nargs="*", default=[], help="extra firmware sources to link (e.g. a module under test)")
    parser.add_argument("--define", nargs="*", default=[], help="extra preprocessor defines")
    parser.add_argument("--out", default=str(ROOT / "build/gui_host"), help="output folder")
    parser.add_argument("--filter", default=None, help="only scenes whose name contains this")
    parser.add_argument("--scale", type=int, default=3)
    parser.add_argument("--palette", choices=sorted(LCD), default="lcd")
    parser.add_argument("--columns", type=int, default=4)
    parser.add_argument("--raw", action="store_true", help="also keep 1:1 black-and-white PNGs")
    parser.add_argument(
        "--export", nargs="*", default=[], metavar="SCENE:STATE:PATH",
        help="write one state as a 1:1 black-on-white PNG, e.g. for assets/slideshow frames")
    args = parser.parse_args()

    if not (ROOT / "build/icons/assets_icons.c").exists():
        sys.exit("build/icons/assets_icons.c is missing: run ./fbt once")

    cc = find_compiler()
    out = Path(args.out)
    cache = ROOT / "build/gui_host_cache"
    out.mkdir(parents=True, exist_ok=True)

    scene_files = []
    for item in args.scenes:
        p = Path(item)
        scene_files += sorted(p.glob("*.c")) if p.is_dir() else [p]

    names = []
    for f in scene_files:
        names += re.findall(r"^HOST_SCENE\((\w+),", f.read_text(encoding="utf-8"), re.M)
    registry = cache / "scene_list.c"
    cache.mkdir(parents=True, exist_ok=True)
    registry.write_text(
        '#include "host_scene.h"\n'
        + "".join(f"extern const HostScene host_scene_{n};\n" for n in names)
        + "const HostScene* const host_scenes[] = {"
        + ", ".join(f"&host_scene_{n}" for n in names)
        + (", " if names else "")
        + "0};\n"
        + f"const size_t host_scene_count = {len(names)};\n",
        encoding="utf-8",
    )

    defines = list(args.define)
    objects = []
    for src in FIRMWARE_SOURCES + list(args.extra):
        source = ROOT / src
        obj = cache / "fw" / (src.replace("/", "_").replace("\\", "_") + ".o")
        compile_object(cc, source, obj, defines)
        objects.append(obj)
    for src in [HERE / "host_shim.c", HERE / "host_view.c", HERE / "render_main.c", registry] + scene_files:
        obj = cache / "local" / (Path(src).stem + ".o")
        if obj.exists():
            obj.unlink()
        compile_object(cc, src, obj, defines)
        objects.append(obj)

    exe = cache / ("render.exe" if os.name == "nt" else "render")
    # elements.c uses roundf: glibc keeps it in libm, the MSVC runtime does not
    libm = [] if os.name == "nt" else ["-lm"]
    subprocess.run([cc, *map(str, objects), "-o", str(exe), *libm], check=True)

    raw_dir = cache / "raw"
    shutil.rmtree(raw_dir, ignore_errors=True)
    raw_dir.mkdir()
    cmd = [str(exe), str(raw_dir)] + ([args.filter] if args.filter else [])
    subprocess.run(cmd, check=True, timeout=120)

    by_scene = {}
    for raw in sorted(raw_dir.glob("*.raw")):
        scene, state = raw.stem.rsplit("_", 1)
        by_scene.setdefault(scene, []).append((int(state), decode(raw.read_bytes())))
    for scene, frames in by_scene.items():
        frames.sort()
        pixels = [f for _, f in frames]
        sheet(out / f"{scene}.png", pixels, args.scale, args.palette, args.columns)
        if args.raw:
            for state, f in frames:
                write_png(out / f"{scene}_{state:02d}_1x.png", f, 128, 64, 1, "mono")
    # Contact sheets for the design notes. Keep the ordering tied to named scene states.
    concepts = sorted(n for n in by_scene if re.match(r"c\d\d_", n))
    if len(concepts) == 10:
        sheet(out / "concepts.png", [by_scene[n][0][1] for n in concepts], 2, args.palette, 5)
    variants = ("r1_strip", "r2_named", "r3_titlebar")
    if all(n in by_scene for n in variants):
        sheet(out / "ribbon_variants.png", [dict(by_scene[n])[1] for n in variants], 3, args.palette, 3)
    if "brand_updated" in by_scene and "firstboot" in by_scene:
        tour = [by_scene["brand_updated"][0][1]] + [pixels for _, pixels in by_scene["firstboot"]]
        sheet(out / "tour.png", tour, 2, args.palette, 4)
    sampler = [("brand_updater", 1), ("firstboot", 0), ("firstboot", 1),
               ("ribbon_menu", 1), ("ribbon_menu", 6), ("badbt_devices", 1),
               ("security_key", 2), ("security_key", 3), ("security_key", 7)]
    if all(n in by_scene for n, _ in sampler):
        sheet(out / "interface.png", [dict(by_scene[n])[i] for n, i in sampler], 3, args.palette, 3)
    for spec in args.export:
        scene, state, path = spec.split(":", 2)
        frames = dict(by_scene.get(scene, []))
        if int(state) not in frames:
            sys.exit(f"--export: no frame {scene} state {state}")
        target = Path(path) if Path(path).is_absolute() else ROOT / path
        target.parent.mkdir(parents=True, exist_ok=True)
        write_png(target, frames[int(state)], 128, 64, 1, "mono")
    print(f"{sum(len(v) for v in by_scene.values())} frames from {len(by_scene)} scenes -> {out}")


if __name__ == "__main__":
    main()
