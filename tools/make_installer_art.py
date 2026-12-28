#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draws the installer's pictures (cmake/Packaging.cmake) into cmake/installer/:

- banner.png: across the top of the pages with a header, behind the page's
  title: dark, with the board's number strip and squares along the foot.
- watermark.png: down the left of every page. The name, the pieces, and the
  bank's fan of squares (as in the icon) rising from the foot.

Our own drawings in the board's colours (Theme.qml), with the pieces
(resources/markers) and the board's font. Drawn at twice the size and scaled
down. Run it again after a change:

    python3 tools/make_installer_art.py
"""

import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "cmake" / "installer"
MARKERS = ROOT / "resources" / "markers"
FONT = ROOT / "resources" / "fonts" / "IBMPlexSansCondensed-Bold.ttf"

# The board's colours (Theme.qml).
BASE = (18, 21, 25)  # boardBase
NAVY = (36, 50, 74)  # navy
EDGE = "#4f6f96"
STRIP = "#f4d04c"
CREAM = "#eeeadc"
# The squares round the board, in the order of a stretch of it.
SQUARES = ["#eec94c", "#d07b3c", "#eec94c", "#e9aba4", "#3f8a6c", "#eec94c", "#4a7bbf",
           "#cc4a3c", "#eec94c", "#d07b3c", "#3f8a6c", "#e9aba4"]
FAN = ["#3f8a6c", "#4a7bbf", "#cc4a3c", "#d07b3c", "#4a7bbf", "#3f8a6c"]

K = 2  # drawn at twice the size

# The wizard's size (Packaging.cmake), which the pictures are made for.
BANNER = (820, 84)
WATERMARK = (200, 560)


def gradient(size, left, right, vertical=False):
    w, h = size
    img = Image.new("RGB", size)
    d = ImageDraw.Draw(img)
    n = h if vertical else w
    for i in range(n):
        t = i / max(1, n - 1)
        c = tuple(round(a + (b - a) * t) for a, b in zip(left, right))
        if vertical:
            d.line([(0, i), (w, i)], fill=c)
        else:
            d.line([(i, 0), (i, h)], fill=c)
    return img


def piece(name, height, flip=False):
    img = Image.open(MARKERS / name / "side.png").convert("RGBA")
    img = img.crop(img.getbbox())
    if flip:
        img = img.transpose(Image.FLIP_LEFT_RIGHT)
    w = round(img.width * height / img.height)
    return img.resize((w, height), Image.LANCZOS)


def squares_row(d, x0, x1, y, h, gap):
    """The board's squares side by side, as along its edge."""
    size = h * 1.6
    x, i = x0, 0
    while x < x1:
        d.rectangle([x, y, min(x + size, x1), y + h], fill=SQUARES[i % len(SQUARES)])
        x += size + gap
        i += 1


def banner():
    w, h = BANNER[0] * K, BANNER[1] * K
    img = gradient((w, h), BASE, NAVY).convert("RGBA")
    d = ImageDraw.Draw(img)
    # The yellow number strip and the squares along the foot.
    strip = 5 * K
    d.rectangle([0, h - strip * 4, w, h - strip * 3], fill=STRIP)
    squares_row(d, 0, w, h - strip * 3 + 2 * K, strip * 3 - 2 * K, 2 * K)
    return img.resize(BANNER, Image.LANCZOS)


def watermark():
    w, h = WATERMARK[0] * K, WATERMARK[1] * K
    img = gradient((w, h), NAVY, BASE, vertical=True).convert("RGBA")
    d = ImageDraw.Draw(img)

    # The name, at the top.
    font = ImageFont.truetype(str(FONT), 46 * K)
    text = "FINANS"
    tw = d.textlength(text, font=font)
    d.text(((w - tw) / 2, 40 * K), text, font=font, fill=CREAM)
    d.rectangle([(w - tw) / 2, 100 * K, (w + tw) / 2, 104 * K], fill=STRIP)

    # The pieces, one above the other, all heading the same way.
    y = 150 * K
    for name, flip in (("train_red", False), ("car_blue", True), ("boat_teal", True), ("plane_orange", True)):
        p = piece(name, 40 * K, flip)
        img.alpha_composite(p, ((w - p.width) // 2, y))
        y += 56 * K

    # The bank's fan of squares round the strip, rising from the foot.
    cx, cy = w / 2, h + 40 * K
    r_out, r_strip, r_in = 190 * K, 128 * K, 100 * K
    a0, a1 = 180, 360
    step = (a1 - a0) / len(FAN)
    for i, colour in enumerate(FAN):
        d.pieslice([cx - r_out, cy - r_out, cx + r_out, cy + r_out], a0 + i * step, a0 + (i + 1) * step, fill=colour)
    for i in range(len(FAN) + 1):
        a = math.radians(a0 + i * step)
        d.line([(cx + r_strip * math.cos(a), cy + r_strip * math.sin(a)),
                (cx + r_out * math.cos(a), cy + r_out * math.sin(a))], fill=BASE, width=4 * K)
    d.pieslice([cx - r_strip, cy - r_strip, cx + r_strip, cy + r_strip], a0, a1, fill=STRIP)
    d.ellipse([cx - r_in, cy - r_in, cx + r_in, cy + r_in], fill=BASE)
    # The blue rim down the right side, as round the board.
    d.rectangle([w - 4 * K, 0, w, h], fill=EDGE)
    return img.resize(WATERMARK, Image.LANCZOS)


def main() -> None:
    banner().convert("RGB").save(OUT / "banner.png", optimize=True)
    watermark().convert("RGB").save(OUT / "watermark.png", optimize=True)
    print(f"Wrote {OUT}/banner.png and watermark.png")


if __name__ == "__main__":
    main()
