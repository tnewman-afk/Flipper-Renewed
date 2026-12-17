#!/usr/bin/env python3
"""Build the README artwork from the firmware's own assets.

    python documentation/readme/make_art.py

* banner.svg: the FLIPPER-RENEWED wordmark in a 5x7 pixel font, with the dolphin from
  assets/dolphin/external/L1_Furippa1_128x64 traced into the picture pixel for pixel.
* *.gif: dolphin animations from assets/dolphin/external, played at their own frame order and
  rate, on the orange LCD with a Flipper-style bezel.

Needs Pillow.
"""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).resolve().parent
ANIMS = ROOT / "assets/dolphin/external"

ORANGE = (255, 130, 0)
INK = (0, 0, 0)
BEZEL = (28, 28, 30)

FONT = {
    "F": ["#####", "#....", "#....", "####.", "#....", "#....", "#...."],
    "L": ["#....", "#....", "#....", "#....", "#....", "#....", "#####"],
    "I": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"],
    "P": ["####.", "#...#", "#...#", "####.", "#....", "#....", "#...."],
    "E": ["#####", "#....", "#....", "####.", "#....", "#....", "#####"],
    "R": ["####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"],
    "N": ["#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"],
    "W": ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"],
    "D": ["####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."],
    "-": [".....", ".....", ".....", ".###.", ".....", ".....", "....."],
}


def frames(name):
    """Frames of an animation in its play order, and its frame time in ms."""
    folder = ANIMS / name
    meta = dict(
        line.split(":", 1) for line in (folder / "meta.txt").read_text().splitlines() if ":" in line
    )
    order = [int(n) for n in meta["Frames order"].split()]
    rate = int(meta["Frame rate"])
    images = {}
    for n in set(order):
        images[n] = Image.open(folder / f"frame_{n}.png").convert("1")
    return [images[n] for n in order], 1000 // rate


def lcd(frame, scale):
    """A frame on the orange LCD, in a dark rounded bezel"""
    w, h = frame.size
    pad = 4 * scale
    screen = Image.new("RGB", (w, h), ORANGE)
    screen.paste(INK, mask=Image.eval(frame, lambda v: 255 - v).convert("1"))
    screen = screen.resize((w * scale, h * scale), Image.NEAREST)
    # Square bezel: GIF has no partial transparency, and white corners show on dark pages
    out = Image.new("RGB", (w * scale + 2 * pad, h * scale + 2 * pad), BEZEL)
    out.paste(screen, (pad, pad))
    return out


def gif(name, out_name, scale=3, limit=None):
    images, ms = frames(name)
    if limit:
        images = images[:limit]
    rendered = [lcd(f, scale).convert("P", palette=Image.ADAPTIVE, colors=4) for f in images]
    rendered[0].save(
        OUT / out_name,
        save_all=True,
        append_images=rendered[1:],
        duration=ms,
        loop=0,
        optimize=True,
        disposal=1,
    )
    print(f"{out_name}: {len(rendered)} frames, {(OUT / out_name).stat().st_size // 1024} KB")


def pixel_text(text, x, y, scale, fill, extra=""):
    rects = []
    for i, ch in enumerate(text):
        for row, bits in enumerate(FONT[ch]):
            col = 0
            while col < 5:
                if bits[col] == "#":
                    start = col
                    while col < 5 and bits[col] == "#":
                        col += 1
                    rects.append(
                        f'<rect x="{x + (i * 6 + start) * scale}" y="{y + row * scale}" '
                        f'width="{(col - start) * scale}" height="{scale}"/>'
                    )
                else:
                    col += 1
    return f'<g fill="{fill}"{extra}>' + "".join(rects) + "</g>"


def bitmap_rects(frame, x, y, scale):
    """1-bit frame as runs of black pixels"""
    w, h = frame.size
    px = frame.load()
    rects = []
    for row in range(h):
        col = 0
        while col < w:
            if px[col, row] == 0:
                start = col
                while col < w and px[col, row] == 0:
                    col += 1
                rects.append(
                    f'<rect x="{x + start * scale}" y="{y + row * scale}" '
                    f'width="{(col - start) * scale}" height="{scale}"/>'
                )
            else:
                col += 1
    return "".join(rects)


def banner():
    width, height = 1280, 400
    text = "FLIPPER-RENEWED"
    scale = 7
    text_w = len(text) * 6 * scale - scale
    tx, ty = 64, 118

    # The dolphin, on its own orange screen at the right
    frame = Image.open(ANIMS / "L1_Furippa1_128x64/frame_0.png").convert("1")
    ds = 3
    dw, dh = 128 * ds, 64 * ds
    dx, dy = width - dw - 64, (height - dh) // 2 - 6

    svg = f"""<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}" shape-rendering="crispEdges">
<title>Flipper Renewed</title>
<defs>
  <linearGradient id="ink" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#ffb347"/>
    <stop offset="0.55" stop-color="#ff8200"/>
    <stop offset="1" stop-color="#e25d00"/>
  </linearGradient>
  <pattern id="scan" width="4" height="4" patternUnits="userSpaceOnUse">
    <rect width="4" height="2" fill="#ffffff" fill-opacity="0.035"/>
  </pattern>
  <pattern id="dots" width="16" height="16" patternUnits="userSpaceOnUse">
    <rect x="7" y="7" width="2" height="2" fill="#ff8200" fill-opacity="0.12"/>
  </pattern>
  <style>
    @keyframes blink {{ 0%, 49% {{ opacity: 1 }} 50%, 100% {{ opacity: 0 }} }}
    .cursor {{ animation: blink 1.1s steps(1) infinite }}
  </style>
</defs>
<rect width="{width}" height="{height}" rx="28" fill="#101012"/>
<rect width="{width}" height="{height}" rx="28" fill="url(#dots)"/>
{pixel_text(text, tx + scale, ty + scale, scale, "#3a1d00")}
{pixel_text(text, tx, ty, scale, "url(#ink)")}
<rect class="cursor" x="{tx + text_w + scale * 2}" y="{ty}" width="{scale * 3}" height="{scale * 7}" fill="#ff8200"/>
<text x="{tx}" y="{ty + 7 * scale + 52}" font-family="ui-monospace, SFMono-Regular, Menlo, Consolas, monospace" font-size="24" fill="#ffb347">custom firmware for Flipper Zero</text>
<text x="{tx}" y="{ty + 7 * scale + 88}" font-family="ui-monospace, SFMono-Regular, Menlo, Consolas, monospace" font-size="18" fill="#8a8a90">Momentum + Unleashed + official · BadBT · DuckyScript 3 · Ribbon</text>
<rect x="{dx - 12}" y="{dy - 12}" width="{dw + 24}" height="{dh + 24}" rx="16" fill="#1c1c1e" stroke="#2c2c30" stroke-width="2"/>
<rect x="{dx}" y="{dy}" width="{dw}" height="{dh}" fill="#ff8200"/>
<g fill="#000000">{bitmap_rects(frame, dx, dy, ds)}</g>
<rect x="{dx}" y="{dy}" width="{dw}" height="{dh}" fill="url(#scan)"/>
<rect width="{width}" height="{height}" rx="28" fill="url(#scan)"/>
</svg>
"""
    (OUT / "banner.svg").write_text(svg, encoding="utf-8", newline="\n")
    print(f"banner.svg: {(OUT / 'banner.svg').stat().st_size // 1024} KB")


if __name__ == "__main__":
    banner()
    gif("L2_Hacking_pc_128x64", "hacking.gif", scale=3)
    gif("L1_Waves_128x50", "waves.gif", scale=3)
    gif("L2_Dj_128x64", "dj.gif", scale=2)
    gif("L3_Hijack_radio_128x64", "radio.gif", scale=2)
    gif("L2_Coding_in_the_shell_128x64", "coding.gif", scale=2)
    gif("L2_Soldering_128x64", "soldering.gif", scale=2)
    gif("L1_Tv_128x47", "tv.gif", scale=2)
