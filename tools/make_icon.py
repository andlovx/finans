#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draws the game's icon and writes it as resources/icon/finans.png (512 px),
finans.ico (Windows, 16-256 px) and finans.icns (macOS), and as the Android
launcher icon, src/app/android/res/mipmap-*/ic_launcher.png (48-192 px).

The icon is the board's bank seen from above: the fan of coloured squares
round the yellow number strip, on the black print in the blue rim, with an F
in the middle. Drawn with Pillow at 1024 px and scaled down. Run it again
after a change:

    python3 tools/make_icon.py
"""

import math
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "resources" / "icon"
ANDROID_RES = ROOT / "src" / "app" / "android" / "res"
# Android's screen densities and the launcher icon's size at each.
ANDROID_SIZES = {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}

# The board's colours (Theme.qml).
BASE = "#121519"
EDGE = "#4f6f96"
STRIP = "#f4d04c"
CREAM = "#eeeadc"
FAN = ["#3f8a6c", "#4a7bbf", "#cc4a3c", "#d07b3c", "#4a7bbf", "#3f8a6c"]

S = 1024


def draw() -> Image.Image:
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # The tile: black print in the blue rim.
    m = 40
    d.rounded_rectangle([m, m, S - m, S - m], radius=180, fill=EDGE)
    r = 44
    d.rounded_rectangle([m + r, m + r, S - m - r, S - m - r], radius=140, fill=BASE)

    # The bank: a fan of squares round the strip, open to the right as on
    # the board.
    cx, cy = S * 0.60, S / 2
    r_out, r_strip, r_in = 400, 260, 200
    a0, a1 = 95, 265  # degrees, screen coordinates (0 = right, 90 = down)
    n = len(FAN)
    step = (a1 - a0) / n
    for i, colour in enumerate(FAN):
        s, e = a0 + i * step, a0 + (i + 1) * step
        d.pieslice([cx - r_out, cy - r_out, cx + r_out, cy + r_out], s, e, fill=colour)
    # The gaps between the squares.
    for i in range(n + 1):
        a = math.radians(a0 + i * step)
        d.line([(cx + r_strip * math.cos(a), cy + r_strip * math.sin(a)),
                (cx + r_out * math.cos(a), cy + r_out * math.sin(a))], fill=BASE, width=16)
    # The number strip, and the floor inside it.
    d.pieslice([cx - r_strip, cy - r_strip, cx + r_strip, cy + r_strip], a0, a1, fill=STRIP)
    d.ellipse([cx - r_in, cy - r_in, cx + r_in, cy + r_in], fill=BASE)

    # An F in the middle of the bank.
    fx, fy, h = cx - 70, cy - 120, 240
    w = 52
    d.rectangle([fx, fy, fx + w, fy + h], fill=CREAM)
    d.rectangle([fx, fy, fx + 170, fy + w], fill=CREAM)
    d.rectangle([fx, fy + 95, fx + 135, fy + 95 + w], fill=CREAM)
    return img


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    big = draw()
    big.resize((512, 512), Image.LANCZOS).save(OUT / "finans.png")
    big.save(OUT / "finans.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    big.save(OUT / "finans.icns")
    print(f"Wrote {OUT}/finans.png, finans.ico and finans.icns")
    for density, size in ANDROID_SIZES.items():
        folder = ANDROID_RES / f"mipmap-{density}"
        folder.mkdir(parents=True, exist_ok=True)
        big.resize((size, size), Image.LANCZOS).save(folder / "ic_launcher.png")
    print(f"Wrote {ANDROID_RES}/mipmap-*/ic_launcher.png")


if __name__ == "__main__":
    main()
