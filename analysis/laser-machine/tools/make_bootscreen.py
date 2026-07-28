#!/usr/bin/env python3
"""
Generate Marlin/_Bootscreen.h (128x64 mono) for the laser diode machine, plus a PNG preview.

Source of the design: analysis/laser-machine/bootscreen-draft-idea.png. The draft is roughly
1.6 million pixels; an ST7920 panel has 8192, one bit each, so most of the work here was
deciding what to leave out. See analysis/laser-machine/06-bootscreen.md for that reasoning.

Everything is hand-plotted at 1:1 pixel scale. Rendering a TrueType font at 7 px and
thresholding it produces mush on a panel this small, so the text uses the 5x7 pixel font
defined below and the icons are pixel art. No third-party modules are needed.

Usage:  python3 analysis/laser-machine/tools/make_bootscreen.py
Writes: Marlin/_Bootscreen.h
        analysis/laser-machine/bootscreen-128x64-preview.png   (scaled x6, for eyeballing)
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
    'D': G("####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."),
    'J': G("..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."),
    'L': G("#....", "#....", "#....", "#....", "#....", "#....", "#####"),
    'M': G("#...#", "##.##", "#.#.#", "#...#", "#...#", "#...#", "#...#"),
    'R': G("####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"),
    'W': G("#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"),
    'a': G(".....", ".....", ".###.", "....#", ".####", "#...#", ".####"),
    'b': G("#....", "#....", "####.", "#...#", "#...#", "#...#", "####."),
    'c': G(".....", ".....", ".###.", "#....", "#....", "#....", ".###."),
    'd': G("....#", "....#", ".####", "#...#", "#...#", "#...#", ".####"),
    'e': G(".....", ".....", ".###.", "#...#", "#####", "#....", ".###."),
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

def art(x0, y0, rows, wide=None):
    if wide is not None:
        assert all(len(r) == wide for r in rows), [r for r in rows if len(r) != wide]
    for dy, row in enumerate(rows):
        for dx, c in enumerate(row):
            if c == '#':
                dot(x0 + dx, y0 + dy)

# ---------------------------------------------------------------- pixel art
# Laser head, 15x16: cable stub, finned diode module, a cone tapering to the aperture, the
# beam, and a burst where it lands. This is the draft's left-hand element and the one piece
# of art that says "laser" rather than "some machine", so it gets the full 15 px the left
# margin allows and is drawn as solid mass rather than outline. An outlined body with fins
# inside turns into an unreadable grid at this scale, so the caps are filled and only the
# midsection is finned. The work surface it fires at is the shared ground line below.
LASER_HEAD = [
    ".........###...",   # cable leaving the module, angled up and to the right
    ".......###.....",
    "..###########..",   # module body, solid cap
    "..###########..",
    "..#.#.#.#.#.#..",   # heatsink fins
    "..#.#.#.#.#.#..",
    "..###########..",
    "..###########..",
    "...#########...",   # cone down to the lens
    "....#######....",
    ".....#####.....",
    "......###......",
    ".......#.......",   # aperture
    ".......#.......",   # beam
    "....#..#..#....",   # burst at the focal point
    ".....#.#.#.....",
]

# Laser radiation warning triangle, 15x13. Two-pixel-tall steps on the edges are inherent to
# a 15x13 triangle; at this size it still reads as a triangle. The interior is only 7 px
# across at its widest, so the draft's fine starburst becomes a solid core with four short
# rays. Any more rays than this and the interior fills in solid.
WARNING = [
    ".......#.......",
    "......#.#......",
    "......#.#......",
    ".....#...#.....",
    ".....#.#.#.....",   # ray up
    "....#..#..#....",
    "....#.###.#....",   # core
    "...#..###..#...",
    "..#..#.#.#..#..",   # rays out to the sides
    "..#....#....#..",   # ray down
    ".#...........#.",
    ".#...........#.",
    "###############",
]

# ---------------------------------------------------------------- compose
# 1. Logo block: rounded frame holding "Marlin" at 2x with a superscript 2 beside it.
#    The box is sized to fit text + gap + superscript so the 2 never lands on the 'n'.
logo_txt, sup = "Marlin", "2"
logo_w = text_width(logo_txt, 2)              # 6 glyphs at 2x = 65 px
sup_w = text_width(sup, 1)                    # 5 px
PAD, GAP = 3, 2
box_w = PAD + logo_w + GAP + sup_w + PAD
box_x0 = (W - box_w) // 2                     # 25, leaving 25 px of margin each side
box_x1 = box_x0 + box_w - 1
rounded_box(box_x0, 0, box_x1, 17)
text(box_x0 + PAD, 2, logo_txt, 2)
text(box_x0 + PAD + logo_w + GAP, 2, sup, 1)  # superscript, aligned with the cap line

# 2. Laser head on the left and warning triangle on the right, as in the draft, both sitting
#    on y17 together with the bottom of the logo frame. Grounding all three on one line is
#    what stops the top band from looking like three objects floating at random heights.
#    The triangle is therefore placed by its base rather than its apex, which is why it
#    starts lower than the head: a 13-row sign next to a 16-row head.
GROUND = 17
art(5, GROUND - 16, LASER_HEAD, wide=15)
hline(2, 22, GROUND)                          # work surface the beam is pointed at
art(108, GROUND - 12, WARNING, wide=15)

# 3. Machine line. 19 characters is 113 px, so this is the longest string that fits.
center_text(20, "Laser Diode Machine")

# 4. Status badge, framed by inset rules rather than full-width bars so the screen does
#    not read as a stack of black stripes.
hline(6, W - 7, 29)
center_text(31, "Laser Ready")
hline(6, W - 7, 40)

# 5. Author block, two lines as in the draft. "Website: tuanquynh.com" is 131 px against
#    128 available, so the label is shortened to "Web:" and the spaces around the colons
#    are dropped.
center_text(44, "Author: Jason")
center_text(53, "Web: tuanquynh.com")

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
    " * Laser diode machine build. Generated by",
    " * analysis/laser-machine/tools/make_bootscreen.py: edit the script and re-run it",
    " * rather than editing this file by hand.",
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

write_png(root / "analysis/laser-machine/bootscreen-128x64-preview.png")

# ASCII dump, handy when working over a terminal.
print("\n".join("".join("#" if v else "." for v in row) for row in px))
print(f"\n{W}x{H}, {len(rows_out) * (W // 8)} bytes -> Marlin/_Bootscreen.h")
