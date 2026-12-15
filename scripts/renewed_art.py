"""Flipper Renewed brand art: wordmark, mark and the bitmaps derived from them.

Every glyph is drawn by hand on a pixel grid below, so the art stays crisp at 1 bit and can be
regenerated. Outputs:

    assets/icons/Update/Updating_Logo_62x15.png    updater wordmark
    tests/renewed/gui/scenes/brand_art.h           the same bitmaps for host-rendered slides

    python scripts/renewed_art.py [--preview DIR]
"""
import argparse
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Wordmark: 9 px caps, 2 px strokes, flat terminals. Width varies per letter.
BIG = {
    "R": [
        "######.",
        "##...##",
        "##...##",
        "##..##.",
        "#####..",
        "##.##..",
        "##..##.",
        "##...##",
        "##...##",
    ],
    "E": [
        "######",
        "##....",
        "##....",
        "##....",
        "#####.",
        "##....",
        "##....",
        "##....",
        "######",
    ],
    "N": [
        "##...##",
        "###..##",
        "###..##",
        "####.##",
        "##.####",
        "##..###",
        "##..###",
        "##...##",
        "##...##",
    ],
    "W": [
        "##.....##",
        "##.....##",
        "##.....##",
        "##..#..##",
        "##.###.##",
        "##.###.##",
        "#########",
        "###...###",
        "##.....##",
    ],
    "D": [
        "#####..",
        "##..##.",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        "##..##.",
        "#####..",
    ],
    "F": [
        "######",
        "##....",
        "##....",
        "##....",
        "#####.",
        "##....",
        "##....",
        "##....",
        "##....",
    ],
    "L": [
        "##....",
        "##....",
        "##....",
        "##....",
        "##....",
        "##....",
        "##....",
        "##....",
        "######",
    ],
    "I": ["##"] * 9,
    "P": [
        "######.",
        "##...##",
        "##...##",
        "##...##",
        "######.",
        "##.....",
        "##.....",
        "##.....",
        "##.....",
    ],
    "U": [
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        ".#####.",
    ],
    "A": [
        ".#####.",
        "##...##",
        "##...##",
        "##...##",
        "#######",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
    ],
    "T": [
        "######",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
    ],
    " ": ["...."] * 9,
}

# Caption: 5 px caps, 1 px strokes.
SMALL = {
    "A": [".#.", "#.#", "###", "#.#", "#.#"],
    "D": ["##.", "#.#", "#.#", "#.#", "##."],
    "E": ["###", "#..", "##.", "#..", "###"],
    "F": ["###", "#..", "##.", "#..", "#.."],
    "I": ["#", "#", "#", "#", "#"],
    "L": ["#..", "#..", "#..", "#..", "###"],
    "M": ["#...#", "##.##", "#.#.#", "#...#", "#...#"],
    "N": ["#..#", "##.#", "#.##", "#..#", "#..#"],
    "P": ["##.", "#.#", "##.", "#..", "#.."],
    "R": ["##.", "#.#", "##.", "#.#", "#.#"],
    "T": ["###", ".#.", ".#.", ".#.", ".#."],
    "U": ["#.#", "#.#", "#.#", "#.#", "###"],
    "W": ["#...#", "#...#", "#.#.#", "##.##", "#...#"],
    " ": ["..", "..", "..", "..", ".."],
}

# The mark: the wordmark's R knocked out of a solid rounded tile, like an app icon.
MARK_SIZE = 15


class Bitmap:
    def __init__(self, width, height):
        self.width, self.height = width, height
        self.px = [[0] * width for _ in range(height)]

    def set(self, x, y, value=1):
        if 0 <= x < self.width and 0 <= y < self.height:
            self.px[y][x] = value

    def blit(self, rows, x, y, value=1):
        for dy, row in enumerate(rows):
            for dx, c in enumerate(row):
                if c == "#":
                    self.set(x + dx, y + dy, value)

    def png(self, path, scale=1):
        rows = []
        for y in range(self.height * scale):
            line = bytearray([0])
            for x in range(self.width * scale):
                line.append(0 if self.px[y // scale][x // scale] else 255)
            rows.append(bytes(line))

        def chunk(kind, data):
            body = kind + data
            return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

        head = struct.pack(">IIBBBBB", self.width * scale, self.height * scale, 8, 0, 0, 0, 0)
        Path(path).parent.mkdir(parents=True, exist_ok=True)
        Path(path).write_bytes(
            b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head)
            + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b"")
        )

    def xbm(self, name):
        """canvas_draw_xbm layout: rows of LSB-first bytes."""
        data = []
        for y in range(self.height):
            for bx in range(0, self.width, 8):
                byte = 0
                for bit in range(8):
                    x = bx + bit
                    if x < self.width and self.px[y][x]:
                        byte |= 1 << bit
                data.append(byte)
        body = ",".join(f"0x{b:02x}" for b in data)
        return (
            f"#define {name.upper()}_W {self.width}\n#define {name.upper()}_H {self.height}\n"
            f"static const uint8_t {name}[] = {{{body}}};\n"
        )


def scaled(bitmap, factor):
    out = Bitmap(bitmap.width * factor, bitmap.height * factor)
    for y in range(out.height):
        for x in range(out.width):
            out.px[y][x] = bitmap.px[y // factor][x // factor]
    return out


def text_width(font, text, gap):
    return sum(len(font[c][0]) for c in text) + gap * (len(text) - 1)


def draw_text(bitmap, font, text, x, y, gap=1, value=1):
    for c in text:
        bitmap.blit(font[c], x, y, value)
        x += len(font[c][0]) + gap
    return x


def wordmark(word="RENEWED"):
    width = text_width(BIG, word, 1)
    bmp = Bitmap(width, 9)
    draw_text(bmp, BIG, word, 0, 0)
    return bmp


def updater_logo():
    """62x15: wordmark over a caption, the caption flanked by short rules."""
    bmp = Bitmap(62, 15)
    word = "RENEWED"
    x = (62 - text_width(BIG, word, 1)) // 2
    draw_text(bmp, BIG, word, x, 0)
    caption = "FLIPPER FIRMWARE"
    cw = text_width(SMALL, caption, 1)
    cx = (62 - cw) // 2
    draw_text(bmp, SMALL, caption, cx, 10)
    return bmp


def mark(size=MARK_SIZE):
    """Solid tile with corners cut 2 px deep and the R in background colour."""
    bmp = Bitmap(size, size)
    for y in range(size):
        for x in range(size):
            corner = min(x, size - 1 - x) + min(y, size - 1 - y)
            if corner >= 2:
                bmp.set(x, y)
    r = BIG["R"]
    bmp.blit(r, (size - len(r[0])) // 2 + 1, (size - len(r)) // 2, value=0)
    return bmp


def frame():
    return Bitmap(128, 64)


def anim_orbit():
    """The tile mark with a comet circling it, wordmark below."""
    import math

    frames = []
    big = scaled(mark(15), 2)
    word = wordmark()
    steps = 16
    for i in range(steps):
        f = frame()
        f.blit(["".join("#" if v else "." for v in row) for row in big.px], 49, 6)
        f.blit(["".join("#" if v else "." for v in row) for row in word.px], 37, 50)
        for tail, size in ((0, 3), (1, 2), (2, 2), (3, 1), (4, 1)):
            angle = 2 * math.pi * ((i - tail) % steps) / steps - math.pi / 2
            cx = 64 + round(24 * math.cos(angle))
            cy = 21 + round(19 * math.sin(angle))
            for dy in range(size):
                for dx in range(size):
                    f.set(cx + dx - size // 2, cy + dy - size // 2)
        frames.append(f)
    return frames


def anim_typewriter():
    """RENEWED typed out at double size, a cursor, then an underline sweep and a hold."""
    word = "RENEWED"
    frames = []
    x0 = (128 - text_width(BIG, word, 1) * 2) // 2
    y0 = 16

    def draw_upto(f, count):
        x = x0
        for c in word[:count]:
            g = BIG[c]
            for dy, row in enumerate(g):
                for dx, ch in enumerate(row):
                    if ch == "#":
                        for sy in range(2):
                            for sx in range(2):
                                f.set(x + dx * 2 + sx, y0 + dy * 2 + sy)
            x += (len(g[0]) + 1) * 2
        return x

    for count in range(len(word) + 1):
        for blink in (True, False) if count in (0, len(word)) else (True,):
            f = frame()
            x = draw_upto(f, count)
            if blink:
                for yy in range(y0, y0 + 18):
                    for xx in range(x, x + 4):
                        f.set(xx, yy)
            frames.append(f)
    total = text_width(BIG, word, 1) * 2
    for step in range(1, 9):
        f = frame()
        draw_upto(f, len(word))
        for xx in range(x0, x0 + total * step // 8):
            f.set(xx, y0 + 22)
            f.set(xx, y0 + 23)
        frames.append(f)
    caption_w = text_width(SMALL, "FLIPPER FIRMWARE", 1)
    for _ in range(4):
        f = frame()
        draw_upto(f, len(word))
        for xx in range(x0, x0 + total):
            f.set(xx, y0 + 22)
            f.set(xx, y0 + 23)
        draw_text(f, SMALL, "FLIPPER FIRMWARE", (128 - caption_w) // 2, y0 + 28)
        frames.append(f)
    return frames


def anim_pulse():
    """Rings expand from the tile, like a signal leaving the Flipper."""
    frames = []
    tile = mark(15)
    for i in range(8):
        f = frame()
        for r in (i * 4, i * 4 + 16, i * 4 + 32):
            if r <= 10 or r > 44:
                continue
            for x in range(64 - r, 64 + r + 1):
                for y in (32 - r // 2, 32 + r // 2):
                    if (x + y) % 2 == 0:
                        f.set(x, y)
            for y in range(32 - r // 2, 32 + r // 2 + 1):
                for x in (64 - r, 64 + r):
                    if (x + y) % 2 == 0:
                        f.set(x, y)
        f.blit(["".join("#" if v else "." for v in row) for row in tile.px], 57, 25)
        frames.append(f)
    return frames


ANIMATIONS = {
    "Renewed_Orbit_128x64": (anim_orbit, 6),
    "Renewed_Type_128x64": (anim_typewriter, 4),
    "Renewed_Pulse_128x64": (anim_pulse, 4),
}


def write_pack(pack_dir):
    manifest = ["Filetype: Flipper Animation Manifest", "Version: 1", ""]
    for name, (build, rate) in ANIMATIONS.items():
        frames = build()
        out = pack_dir / "Anims" / name
        out.mkdir(parents=True, exist_ok=True)
        for old in out.glob("frame_*.png"):
            old.unlink()
        for i, f in enumerate(frames):
            f.png(out / f"frame_{i}.png")
        order = " ".join(str(i) for i in range(len(frames)))
        (out / "meta.txt").write_text(
            "Filetype: Flipper Animation\nVersion: 1\n\nWidth: 128\nHeight: 64\n"
            f"Passive frames: {len(frames)}\nActive frames: 0\nFrames order: {order}\n"
            f"Active cycles: 0\nFrame rate: {rate}\nDuration: 360\nActive cooldown: 0\n\n"
            "Bubble slots: 0\n",
            encoding="utf-8",
            newline="\n",
        )
        manifest += [f"Name: {name}", "Min butthurt: 0", "Max butthurt: 18",
                     "Min level: 1", "Max level: 30", "Weight: 3", ""]
    (pack_dir / "Anims" / "manifest.txt").write_text("\n".join(manifest), encoding="utf-8", newline="\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview", help="also write enlarged previews here")
    args = parser.parse_args()

    logo = updater_logo()
    logo.png(ROOT / "assets/icons/Update/Updating_Logo_62x15.png")
    write_pack(ROOT / "assets/packs/Renewed")

    header = ["#pragma once", "/* Generated by scripts/renewed_art.py. */", "#include <stdint.h>"]
    header.append(wordmark().xbm("brand_wordmark"))
    header.append(mark().xbm("brand_mark"))
    header.append(updater_logo().xbm("brand_updater_logo"))
    header.append(wordmark("FLIPPER").xbm("brand_flipper"))
    header.append(scaled(wordmark(), 2).xbm("brand_wordmark_2x"))
    header.append(mark(15).xbm("brand_mark_15"))
    header.append(scaled(mark(15), 2).xbm("brand_mark_30"))
    caption = Bitmap(text_width(SMALL, "FLIPPER FIRMWARE", 1), 5)
    draw_text(caption, SMALL, "FLIPPER FIRMWARE", 0, 0)
    header.append(caption.xbm("brand_caption"))
    out = ROOT / "tests/renewed/gui/scenes/brand_art.h"
    out.write_text("\n".join(header).rstrip("\n") + "\n", encoding="utf-8", newline="\n")

    if args.preview:
        p = Path(args.preview)
        logo.png(p / "updater_logo_x8.png", 8)
        mark().png(p / "mark_x12.png", 12)
        wordmark().png(p / "wordmark_x8.png", 8)


if __name__ == "__main__":
    main()
