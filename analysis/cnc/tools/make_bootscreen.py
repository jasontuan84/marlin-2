#!/usr/bin/env python3
"""
Generate Marlin/_Bootscreen.h (128x64 mono) for the CNC machine, plus a PNG preview.

Everything is hand-plotted at 1:1 pixel scale. Rendering a TrueType font at 7 px and
thresholding it produces mush on a 128x64 panel, so the text uses a 5x7 pixel font
defined below and the icons are pixel art. No third-party modules are needed.

Usage:  python3 analysis/cnc/tools/make_bootscreen.py
Writes: Marlin/_Bootscreen.h
        analysis/cnc/bootscreen-128x64-preview.png   (scaled x6, for eyeballing)
"""

import struct
import zlib
from pathlib import Path

W, H = 128, 64

# ---------------------------------------------------------------- 5x7 pixel font
# Each glyph is 7 rows of 5 columns. '#' lights a pixel.
def G(*rows):
    assert len(rows) == 7 and all(len(r) == 5 for r in rows), rows
    return rows

FONT = {
    ' ': G(".....", ".....", ".....", ".....", ".....", ".....", "....."),
    'A': G(".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"),
    'B': G("####.", "#...#", "####.", "#...#", "#...#", "#...#", "####."),
    'C': G(".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."),
    'D': G("####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."),
    'E': G("#####", "#....", "####.", "#....", "#....", "#....", "#####"),
    'F': G("#####", "#....", "####.", "#....", "#....", "#....", "#...."),
    'H': G("#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"),
    'I': G("#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"),
    'J': G("..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."),
    'L': G("#....", "#....", "#....", "#....", "#....", "#....", "#####"),
    'M': G("#...#", "##.##", "#.#.#", "#...#", "#...#", "#...#", "#...#"),
    'N': G("#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"),
    'O': G(".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."),
    'P': G("####.", "#...#", "#...#", "####.", "#....", "#....", "#...."),
    'R': G("####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"),
    'S': G(".####", "#....", "#....", ".###.", "....#", "....#", "####."),
    'W': G("#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"),
    'Y': G("#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."),
    'a': G(".....", ".....", ".###.", "....#", ".####", "#...#", ".####"),
    'b': G("#....", "#....", "####.", "#...#", "#...#", "#...#", "####."),
    'c': G(".....", ".....", ".###.", "#....", "#....", "#....", ".###."),
    'd': G("....#", "....#", ".####", "#...#", "#...#", "#...#", ".####"),
    'e': G(".....", ".....", ".###.", "#...#", "#####", "#....", ".###."),
    'f': G("..##.", ".#...", "####.", ".#...", ".#...", ".#...", ".#..."),
    'h': G("#....", "#....", "####.", "#...#", "#...#", "#...#", "#...#"),
    'i': G("..#..", ".....", "..#..", "..#..", "..#..", "..#..", "..#.."),
    'l': G(".##..", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."),
    'm': G(".....", ".....", "##.#.", "#.#.#", "#.#.#", "#.#.#", "#...#"),
    'n': G(".....", ".....", "####.", "#...#", "#...#", "#...#", "#...#"),
    'o': G(".....", ".....", ".###.", "#...#", "#...#", "#...#", ".###."),
    'q': G(".....", ".....", ".####", "#...#", ".####", "....#", "....#"),
    'r': G(".....", ".....", "#.##.", "##...", "#....", "#....", "#...."),
    's': G(".....", ".....", ".####", "#....", ".###.", "....#", "####."),
    't': G(".#...", ".#...", "####.", ".#...", ".#...", ".#...", "..##."),
    'u': G(".....", ".....", "#...#", "#...#", "#...#", "#...#", ".####"),
    'y': G(".....", ".....", "#...#", "#...#", ".####", "....#", "####."),
    '2': G(".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"),
    '.': G(".....", ".....", ".....", ".....", ".....", ".##..", ".##.."),
    ':': G(".....", ".##..", ".##..", ".....", ".##..", ".##..", "....."),
    '-': G(".....", ".....", ".....", "#####", ".....", ".....", "....."),
    '/': G("....#", "...#.", "...#.", "..#..", ".#...", ".#...", "#...."),
}

# ---------------------------------------------------------------- canvas helpers
px = [[0] * W for _ in range(H)]

def dot(x, y, v=1):
    if 0 <= x < W and 0 <= y < H:
        px[y][x] = v

def hline(x0, x1, y, v=1):
    for x in range(x0, x1 + 1):
        dot(x, y, v)

def vline(x, y0, y1, v=1):
    for y in range(y0, y1 + 1):
        dot(x, y, v)

def box(x0, y0, x1, y1, v=1):
    hline(x0, x1, y0, v); hline(x0, x1, y1, v)
    vline(x0, y0, y1, v); vline(x1, y0, y1, v)

def fillbox(x0, y0, x1, y1, v=1):
    for y in range(y0, y1 + 1):
        hline(x0, x1, y, v)

def rounded_box(x0, y0, x1, y1):
    """Frame with the four corner pixels dropped. Reads as a radius at this size."""
    box(x0, y0, x1, y1)
    for cx, cy in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
        dot(cx, cy, 0)

def text_width(s, scale=1, spacing=1):
    return (len(s) * (5 * scale + spacing)) - spacing if s else 0

def text(x, y, s, scale=1, spacing=1):
    """Draw with the top-left of the first glyph at (x, y). Returns the end x."""
    for ch in s:
        glyph = FONT.get(ch)
        if glyph is None:
            raise KeyError(f"no glyph for {ch!r}: add it to FONT")
        for gy, row in enumerate(glyph):
            for gx, c in enumerate(row):
                if c == '#':
                    for sy in range(scale):
                        for sx in range(scale):
                            dot(x + gx * scale + sx, y + gy * scale + sy)
        x += 5 * scale + spacing
    return x

def center_text(y, s, scale=1, spacing=1):
    text((W - text_width(s, scale, spacing)) // 2, y, s, scale, spacing)

def art(x0, y0, rows):
    for dy, row in enumerate(rows):
        for dx, c in enumerate(row):
            if c == '#':
                dot(x0 + dx, y0 + dy)

# ---------------------------------------------------------------- pixel art
# Spindle: motor body with two mounting holes, collet, and a tool bit.
SPINDLE = [
    "..######..",
    "..#....#..",
    ".########.",
    ".#......#.",
    ".#.#..#.#.",
    ".#......#.",
    ".#.#..#.#.",
    ".#......#.",
    ".########.",
    "...####...",
    "...#..#...",
    "....##....",
    "....##....",
    "....##....",
    ".....#....",
]

# Cutting marks under the tool, echoing the draft's chip spray.
CHIPS = [
    "#.......#",
    ".#.....#.",
    "..#...#..",
]

def rails(x0, x1, ys):
    """Short horizontal lines beside the spindle, like the draft's motion rails."""
    for y in ys:
        hline(x0, x1, y)

# ---------------------------------------------------------------- compose
# 1. Logo block: rounded frame holding "Marlin" at 2x with a superscript 2 beside it.
#    The box is sized to fit text + gap + superscript so the 2 never lands on the 'n'.
logo_txt, sup = "Marlin", "2"
logo_w = text_width(logo_txt, 2)              # 6 glyphs at 2x = 65 px
sup_w = text_width(sup, 1)                    # 5 px
PAD, GAP = 3, 2
box_w = PAD + logo_w + GAP + sup_w + PAD
box_x0 = (W - box_w) // 2
box_x1 = box_x0 + box_w - 1
rounded_box(box_x0, 0, box_x1, 17)
text(box_x0 + PAD, 2, logo_txt, 2)
text(box_x0 + PAD + logo_w + GAP, 2, sup, 1)  # superscript, aligned with the cap line

# 2. Spindles flanking the logo, with rails and chip spray, as in the draft.
art(2, 2, SPINDLE)
art(W - 12, 2, SPINDLE)
rails(0, 1, (6, 9, 12))
rails(W - 2, W - 1, (6, 9, 12))
art(3, 18, CHIPS)
art(W - 11, 18, CHIPS)

# 3. Machine line.
center_text(20, "for CNC Machine")

# 4. Capability badge, framed by inset rules rather than full-width bars so the screen
#    does not read as a stack of black stripes.
hline(6, W - 7, 29)
center_text(31, "CNC Ready")
hline(6, W - 7, 40)

# 5. Author block, two lines like the draft. "Website:" does not fit at 128 px, so "Web:".
#    Nudged down 2 px now that the base rail is gone, to sit evenly in the space below.
center_text(44, "Author: Jason")
center_text(53, "Web: tuanquynh.com")

# The draft's stacked base bars were dropped: at this size two full-width rules under the
# text just read as clutter and crowd the bottom edge.

# ---------------------------------------------------------------- outputs
root = Path(__file__).resolve().parents[3]

# Marlin bitmap: MSB first, one bit per pixel, 16 bytes per row.
rows_out = []
for y in range(H):
    row = []
    for bx in range(W // 8):
        b = 0
        for bit in range(8):
            if px[y][bx * 8 + bit]:
                b |= 0x80 >> bit
        row.append(b)
    rows_out.append(row)

lines = [
    "/**",
    " * Marlin Firmware custom Boot Screen bitmap",
    " *",
    " * 128x64 for the RepRapDiscount Full Graphic Smart Controller (ST7920).",
    " * CNC machine build. Generated by analysis/cnc/tools/make_bootscreen.py:",
    " * edit the script and re-run it rather than editing this file by hand.",
    " */",
    "#pragma once",
    "",
    "#define CUSTOM_BOOTSCREEN_BMPWIDTH 128",
    "",
    "const unsigned char custom_start_bmp[] PROGMEM = {",
]
for y, row in enumerate(rows_out):
    lines.append("  " + ",".join("0x%02X" % b for b in row) + ("," if y < H - 1 else ""))
lines += ["};", ""]
(root / "Marlin/_Bootscreen.h").write_text("\n".join(lines))

# PNG preview, scaled up so the pixels are visible.
def write_png(path, scale=6):
    ow, oh = W * scale, H * scale
    raw = bytearray()
    for y in range(oh):
        raw.append(0)  # filter type 0
        srow = px[y // scale]
        for x in range(ow):
            raw.append(255 if srow[x // scale] else 0)

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", ow, oh, 8, 0, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
           + chunk(b"IEND", b""))
    Path(path).write_bytes(png)

write_png(root / "analysis/cnc/bootscreen-128x64-preview.png")

# ASCII dump, handy when working over a terminal.
print("\n".join("".join("#" if v else "." for v in row) for row in px))
print(f"\n{W}x{H}, {len(rows_out) * (W // 8)} bytes -> Marlin/_Bootscreen.h")
