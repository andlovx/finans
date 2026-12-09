#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

"""Generates the pictures printed on the board's squares, in resources/pictures/.

Our own drawings in the flat style of the original board's pictures: flat
colour patches and black ink lines. Colours are the board's, shifted towards
blue like the rest of the palette (the photos were taken in warm light).

Each picture is drawn in its own box (see BOXES); the board fits it into the
room the square has for it, keeping its proportions.

Usage: python3 tools/gen_pictures.py
"""
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "resources" / "pictures"

INK = "#13151a"
CREAM = "#f4f1e8"
RED = "#cc4a3c"
BLUE = "#5b86bf"
LIGHT_BLUE = "#9cbbe0"
YELLOW = "#f2cd52"
GREEN = "#5f9a6e"
DARK_GREEN = "#3d7656"
BROWN = "#a8612b"
BRICK = "#c97a45"
SKIN = "#efc8a0"
GREY = "#c9d1da"
W = 1.2  # ink line width


def f(v):
    return ("%.1f" % v).rstrip("0").rstrip(".")


def poly(*pts, close=True):
    d = "M" + " L".join(f(x) + " " + f(y) for x, y in pts)
    return d + (" Z" if close else "")


def rect(x, y, w, h):
    return poly((x, y), (x + w, y), (x + w, y + h), (x, y + h))


def ellipse(cx, cy, rx, ry):
    return (f"M{f(cx - rx)} {f(cy)} A{f(rx)} {f(ry)} 0 1 0 {f(cx + rx)} {f(cy)}"
            f" A{f(rx)} {f(ry)} 0 1 0 {f(cx - rx)} {f(cy)} Z")


def circle(cx, cy, r):
    return ellipse(cx, cy, r, r)


class Picture:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.items = []

    def add(self, d, fill="none", stroke=INK, width=W):
        self.items.append((d, fill, stroke, width))

    def fill(self, d, color):
        self.add(d, color, "none", 0)

    def line(self, d, width=W, color=INK):
        self.add(d, "none", color, width)

    def svg(self):
        out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w * 4}" height="{self.h * 4}" '
               f'viewBox="0 0 {self.w} {self.h}">']
        for d, fill, stroke, width in self.items:
            attrs = f'd="{d}" fill="{fill}"'
            if stroke != "none":
                attrs += (f' stroke="{stroke}" stroke-width="{f(width)}"'
                          ' stroke-linejoin="round" stroke-linecap="round"')
            out.append(f"  <path {attrs}/>")
        out.append("</svg>")
        return "\n".join(out) + "\n"


# --- Shared shapes -----------------------------------------------------------

def person(p, x, feet, h, coat, legs=INK, hat=False, skirt=False, step=0.0, ink=INK, skin=SKIN):
    """A standing or walking person, feet at (x, feet), `h` tall."""
    u = h / 100
    s = step * 8 * u
    top = feet - h
    # Legs
    legs_fill = skin if skirt else legs
    p.add(poly((x - 7 * u, top + 55 * u), (x - 6 * u - s, feet - 3 * u), (x - 1 * u - s, feet - 3 * u),
               (x, top + 62 * u), (x + 1 * u + s, feet - 3 * u), (x + 6 * u + s, feet - 3 * u),
               (x + 7 * u, top + 55 * u)), legs_fill, ink, W * 0.7)
    p.fill(rect(x - 8 * u - s, feet - 4 * u, 8 * u, 4 * u), ink)
    p.fill(rect(x + s, feet - 4 * u, 8 * u, 4 * u), ink)
    # Body
    hem = 78 if skirt else 58
    p.add(poly((x - 6 * u, top + 18 * u), (x - 13 * u, top + 21 * u), (x - 15 * u, top + 50 * u),
               (x - (14 if skirt else 10) * u, top + hem * u), (x + (14 if skirt else 10) * u, top + hem * u),
               (x + 15 * u, top + 50 * u), (x + 13 * u, top + 21 * u), (x + 6 * u, top + 18 * u)), coat, ink, W * 0.7)
    # Head and hat or hair
    p.add(ellipse(x, top + 10 * u, 6 * u, 7.5 * u), skin, ink, W * 0.7)
    if hat:
        p.add(poly((x - 10 * u, top + 5 * u), (x - 5 * u, top + 4 * u), (x - 5 * u, top - 2 * u),
                   (x + 5 * u, top - 2 * u), (x + 5 * u, top + 4 * u), (x + 10 * u, top + 5 * u)), ink, ink, W * 0.7)
    else:
        p.add(poly((x - 6.2 * u, top + 9 * u), (x - 5 * u, top + 3 * u), (x, top + 2 * u),
                   (x + 5 * u, top + 3 * u), (x + 6.2 * u, top + 9 * u), (x + 3 * u, top + 5 * u)), ink, ink, W * 0.5)


def silhouette(p, x, feet, h, hat=False, skirt=False, step=0.0, facing=1):
    """A black walking figure, as on square 1."""
    u = h / 100 * facing
    k = h / 100
    s = step * 10 * k
    top = feet - h
    d = poly(
        (x - 5 * u, top + 17 * k), (x - 12 * u, top + 21 * k), (x - 17 * u - s * 0.6, top + 48 * k),
        (x - 13 * u - s * 0.6, top + 50 * k), (x - 9 * u, top + 30 * k),
        (x - (14 if skirt else 8) * u, top + (66 if skirt else 58) * k),
        (x - 6 * u - s, feet - 3 * k), (x - 14 * u - s, feet), (x - 1 * u - s, feet), (x, top + 66 * k),
        (x + 3 * u + s, feet - 3 * k), (x + 9 * u + s, feet), (x + 9 * u + s, feet - 3 * k),
        (x + (14 if skirt else 8) * u, top + (66 if skirt else 58) * k),
        (x + 9 * u, top + 30 * k), (x + 13 * u + s * 0.6, top + 50 * k), (x + 17 * u + s * 0.6, top + 48 * k),
        (x + 12 * u, top + 21 * k), (x + 5 * u, top + 17 * k))
    p.fill(d, INK)
    p.fill(ellipse(x + 1 * u, top + 10 * k, 6 * k, 7.5 * k), INK)
    if hat:
        p.fill(poly((x - 10 * u, top + 6 * k), (x - 5 * u, top + 4 * k), (x - 5 * u, top - 2 * k),
                    (x + 5 * u, top - 2 * k), (x + 5 * u, top + 4 * k), (x + 11 * u, top + 6 * k)), INK)


def car(p, x, y, w, h, body, glass=CREAM, sign=False):
    """A rounded 1940s car in side view, facing right; (x, y) is the top left."""
    def P(a, b):
        return f(x + a * w) + " " + f(y + b * h)
    d = (f"M{P(0.02, 0.85)} L{P(0.0, 0.6)} Q{P(0.0, 0.42)} {P(0.14, 0.4)} L{P(0.24, 0.38)}"
         f" Q{P(0.32, 0.02)} {P(0.5, 0.02)} Q{P(0.66, 0.02)} {P(0.72, 0.36)}"
         f" L{P(0.9, 0.42)} Q{P(1.0, 0.46)} {P(1.0, 0.62)} L{P(0.99, 0.85)} Z")
    p.add(d, body)
    # Windows
    p.add(f"M{P(0.31, 0.37)} Q{P(0.36, 0.1)} {P(0.47, 0.09)} L{P(0.48, 0.37)} Z", glass, INK, W * 0.8)
    p.add(f"M{P(0.52, 0.37)} L{P(0.52, 0.09)} Q{P(0.63, 0.1)} {P(0.67, 0.37)} Z", glass, INK, W * 0.8)
    # Mudguard line, door, bumper
    p.line(f"M{P(0.05, 0.58)} L{P(0.97, 0.58)}", W * 0.7)
    p.line(f"M{P(0.5, 0.4)} L{P(0.5, 0.82)}", W * 0.7)
    p.fill(rect(x + 0.93 * w, y + 0.62 * h, 0.09 * w, 0.06 * h), CREAM)
    p.line(rect(x + 0.93 * w, y + 0.62 * h, 0.09 * w, 0.06 * h), W * 0.6)
    # Wheels
    for cx in (0.2, 0.8):
        p.add(circle(x + cx * w, y + 0.85 * h, 0.12 * w), INK)
        p.add(circle(x + cx * w, y + 0.85 * h, 0.05 * w), GREY, INK, W * 0.5)
    if sign:
        p.add(rect(x + 0.42 * w, y - 0.1 * h, 0.16 * w, 0.12 * h), YELLOW, INK, W * 0.6)


def windows(p, x, y, cols, rows, dx, dy, w, h, color=INK):
    for i in range(cols):
        for j in range(rows):
            p.line(rect(x + i * dx, y + j * dy, w, h), W * 0.6, color)


def tree(p, x, ground, h, crown=GREEN):
    p.add(poly((x - h * 0.04, ground), (x - h * 0.03, ground - h * 0.5), (x + h * 0.03, ground - h * 0.5),
               (x + h * 0.04, ground)), BROWN, INK, W * 0.7)
    r = h * 0.28
    cy = ground - h + r
    d = (f"M{f(x - r)} {f(cy + r * 0.3)} A{f(r * 0.6)} {f(r * 0.6)} 0 0 1 {f(x - r * 0.5)} {f(cy - r * 0.5)}"
         f" A{f(r * 0.6)} {f(r * 0.6)} 0 0 1 {f(x + r * 0.5)} {f(cy - r * 0.6)}"
         f" A{f(r * 0.6)} {f(r * 0.6)} 0 0 1 {f(x + r)} {f(cy + r * 0.3)}"
         f" A{f(r * 0.6)} {f(r * 0.6)} 0 0 1 {f(x + r * 0.2)} {f(cy + r * 0.9)}"
         f" A{f(r * 0.6)} {f(r * 0.6)} 0 0 1 {f(x - r)} {f(cy + r * 0.3)} Z")
    p.add(d, crown, INK, W * 0.8)


# --- The pictures -------------------------------------------------------------

def taxi():
    p = Picture(100, 100)
    # Town behind: coloured blocks and a white house front
    p.fill(rect(6, 22, 12, 26), RED)
    p.fill(rect(18, 16, 13, 32), BLUE)
    p.fill(rect(31, 21, 14, 27), YELLOW)
    windows(p, 8, 26, 1, 3, 0, 7, 6, 4)
    windows(p, 21, 20, 2, 3, 5, 8, 3, 5)
    windows(p, 34, 25, 2, 3, 5, 7, 3, 4)
    p.add(poly((45, 48), (45, 20), (94, 26), (94, 56)), CREAM)
    for i in range(5):
        x = 50 + i * 9
        p.line(poly((x, 30 + i * 0.6), (x + 4, 30 + i * 0.6), (x + 4, 36), (x, 36)), W * 0.6)
        p.line(poly((x, 41 + i * 0.6), (x + 4, 41 + i * 0.6), (x + 4, 47), (x, 47)), W * 0.6)
    # Street and kerb
    p.line(poly((2, 50), (98, 60), close=False), W * 0.8)
    p.fill("M10 92 Q50 84 96 92 Q60 99 10 96 Z", LIGHT_BLUE)
    # A car behind, and the taxi in front
    car(p, 4, 46, 50, 30, CREAM)
    car(p, 32, 58, 64, 36, CREAM, glass=INK, sign=True)
    return p


def station():
    p = Picture(100, 100)
    # Station buildings on the left, the platform roof on the right
    p.add(rect(4, 20, 18, 52), CREAM)
    p.add(rect(22, 28, 14, 44), GREY)
    windows(p, 7, 25, 2, 5, 7, 9, 4, 5)
    windows(p, 25, 33, 2, 4, 5, 9, 3, 5)
    p.fill(poly((4, 20), (13, 13), (22, 20)), INK)
    p.fill(poly((48, 26), (100, 12), (100, 30), (60, 32)), INK)
    # Overhead wire and the pantograph
    p.line("M0 14 Q50 22 100 20", W * 0.6)
    p.line(poly((56, 34), (50, 22), (62, 22), (58, 34), close=False), W * 0.8)
    # The train: a front and a long side going away to the right
    p.add(poly((62, 36), (98, 44), (98, 70), (62, 78)), "#b0543c")
    for i in range(5):
        x = 66 + i * 6.5
        y0 = 42 + i * 1.3
        p.add(rect(x, y0, 4, 7 - i * 0.4), CREAM, INK, W * 0.6)
    p.line(poly((62, 64), (98, 62), close=False), W * 0.7)
    p.add("M40 78 L40 44 Q40 34 51 34 Q62 34 62 44 L62 78 Z", "#c1603f")
    p.add(rect(43, 42, 7, 9), CREAM, INK, W * 0.7)
    p.add(rect(52, 42, 7, 9), CREAM, INK, W * 0.7)
    p.add(rect(45, 56, 12, 16), "#b0543c", INK, W * 0.7)
    p.add(circle(51, 37.5, 1.6), YELLOW, INK, W * 0.5)
    p.fill(rect(40, 74, 22, 4), INK)
    # Platform with railings, and the track coming towards us
    p.fill(poly((0, 70), (38, 70), (30, 98), (0, 98)), "#e8b39a")
    for i in range(6):
        p.line(poly((3 + i * 6, 70), (3 + i * 6, 62), close=False), W * 0.7, RED)
    p.line(poly((0, 62), (38, 62), close=False), W * 0.9, RED)
    p.line(poly((44, 78), (30, 99), close=False), W)
    p.line(poly((58, 78), (54, 99), close=False), W)
    for i, y in enumerate((82, 87, 93)):
        t = (y - 78) / 21
        p.line(poly((44 - 14 * t - 3, y), (58 - 4 * t + 3, y), close=False), W * 0.7)
    return p


def airport():
    p = Picture(100, 100)
    # The airliner, with a blue cheat line and windows
    p.add("M4 34 Q4 26 14 26 L84 24 Q98 24 98 32 Q98 40 84 40 L14 40 Q4 40 4 34 Z", CREAM)
    p.fill(poly((10, 33), (96, 31), (96, 33.5), (10, 35.5)), BLUE)
    for i in range(10):
        p.fill(rect(22 + i * 6, 28.5, 2.2, 2), INK)
    p.add(poly((4, 31), (2, 12), (10, 12), (18, 27)), CREAM)
    p.fill(poly((4.5, 22), (3.3, 14), (9.4, 14), (14, 22)), RED)
    p.add(poly((40, 38), (30, 62), (40, 62), (60, 38)), GREY)
    p.add(rect(42, 40, 8, 8), GREY, INK, W * 0.7)
    p.line(poly((51, 41), (51, 52), close=False), W * 1.2)
    p.add(poly((90, 28), (96, 28), (97, 32), (92, 32)), INK)
    # Ground and the people going aboard
    p.fill("M0 76 Q40 70 100 74 L100 88 Q50 92 0 86 Z", GREEN)
    p.add(poly((62, 50), (64, 50), (64, 76), (62, 76)), INK)
    p.add(rect(70, 60, 26, 14), YELLOW)
    p.add(rect(72, 62, 6, 5), CREAM, INK, W * 0.6)
    p.add(rect(80, 62, 6, 5), CREAM, INK, W * 0.6)
    p.add(rect(88, 62, 6, 5), CREAM, INK, W * 0.6)
    p.add(circle(76, 75, 2.5), INK)
    p.add(circle(91, 75, 2.5), INK)
    person(p, 18, 84, 26, RED, skirt=True, step=0.4)
    person(p, 30, 82, 28, "#3f5f9c", hat=True, step=-0.3)
    p.add(rect(35, 72, 7, 6), BROWN, INK, W * 0.6)
    person(p, 50, 80, 24, CREAM, legs="#3c4f7c")
    return p


def inherited_lot():
    p = Picture(100, 90)
    # A meadow with trees, a fence and a little house far off
    p.fill(rect(0, 50, 100, 36), "#a7c98f")
    p.fill("M0 50 Q30 44 60 48 Q80 50 100 46 L100 56 L0 58 Z", GREEN)
    p.add(rect(56, 38, 18, 12), LIGHT_BLUE)
    p.add(poly((54, 38), (65, 30), (76, 38)), RED)
    p.fill(rect(63, 43, 4, 7), INK)
    tree(p, 22, 66, 54, GREEN)
    tree(p, 40, 60, 40, DARK_GREEN)
    tree(p, 86, 62, 46, GREEN)
    p.line(poly((4, 78), (96, 74), close=False), W * 0.8)
    p.line(poly((4, 72), (96, 68), close=False), W * 0.8)
    for i in range(9):
        x = 6 + i * 11
        p.line(poly((x, 82 - i * 0.4), (x, 68 - i * 0.4), close=False), W * 0.9)
    return p


def cinema():
    p = Picture(100, 70)
    p.fill(rect(0, 0, 100, 70), INK)
    # The screen with a film on it, between red curtains
    p.add(rect(20, 6, 60, 34), YELLOW, "none", 0)
    p.fill("M36 40 L36 26 Q36 20 41 20 Q46 20 46 26 L46 40 Z", "#d99f3a")
    p.fill(circle(41, 16, 3.2), "#d99f3a")
    p.fill("M56 40 L57 24 Q58 19 62 19 Q66 19 66 24 L67 40 Z", "#d99f3a")
    p.fill(circle(62, 15, 3), "#d99f3a")
    p.fill("M60 13 L64 13 L65 10 L59 10 Z", "#d99f3a")
    for side in (0, 1):
        x0, x1 = (2, 22) if side == 0 else (78, 98)
        p.add(poly((x0, 2), (x1, 2), (x1 - (4 if side == 0 else -4), 30), (x1, 46), (x0, 46)), RED, INK, W * 0.7)
        for k in range(3):
            x = x0 + 4 + k * 5
            p.line(poly((x, 4), (x + (1 if side == 0 else -1), 44), close=False), W * 0.5, "#8f2f27")
    p.fill("M2 2 Q50 9 98 2 L98 6 Q50 12 2 6 Z", RED)
    # Heads of the audience in front
    d = "M0 70 L0 58"
    for i, x in enumerate(range(6, 100, 13)):
        y = 54 + (i % 2) * 3
        d += f" L{f(x - 7)} {f(y + 8)} Q{f(x - 6)} {f(y + 2)} {f(x - 4)} {f(y + 1)}"
        d += f" A4.5 5 0 1 1 {f(x + 4)} {f(y + 1)} Q{f(x + 6)} {f(y + 2)} {f(x + 7)} {f(y + 8)}"
    d += " L100 58 L100 70 Z"
    p.fill(d, "#2c3a52")
    p.line(d, W * 0.6, "#5a6f94")
    return p


def tivoli():
    p = Picture(100, 70)
    # A carousel: the striped roof, flag, the dark middle with horses
    colors = [RED, CREAM, BLUE, CREAM]
    n = 8
    for i in range(n):
        x0 = 10 + 80 * i / n
        x1 = 10 + 80 * (i + 1) / n
        p.add(poly((50, 6), (x0, 30), (x1, 30)), colors[i % 4], INK, W * 0.7)
    p.line(poly((50, 6), (50, 0), close=False), W)
    p.fill(poly((50, 0), (58, 2), (50, 4)), RED)
    d = "M10 30"
    for i in range(8):
        x = 10 + i * 10
        d += f" Q{f(x + 5)} 38 {f(x + 10)} 30"
    p.add(d + " Z", RED, INK, W * 0.7)
    p.add(rect(14, 33, 72, 26), INK)
    for x in (14, 30, 50, 70, 86):
        p.add(rect(x - 1.2, 31, 2.4, 29), YELLOW, INK, W * 0.5)
    for i, x in enumerate((22, 40, 60, 78)):
        y = 42 + (i % 2) * 4
        p.line(poly((x, 33), (x, y), close=False), W * 0.6, YELLOW)
        p.fill(poly((x - 5, y + 2), (x - 3, y - 1), (x + 3, y - 1), (x + 5, y - 4), (x + 7, y - 2),
                    (x + 5, y + 1), (x + 4, y + 6), (x + 2, y + 6), (x + 1, y + 3), (x - 3, y + 3),
                    (x - 4, y + 7), (x - 6, y + 7)), CREAM)
    p.add("M10 58 Q50 66 90 58 L90 62 Q50 70 10 62 Z", BLUE)
    return p


def racecourse():
    p = Picture(100, 70)
    # Turf and the rail
    p.fill("M0 52 Q50 46 100 50 L100 70 L0 70 Z", GREEN)
    p.line("M0 46 Q50 40 100 44", W * 1.4, CREAM)
    for x in range(4, 100, 12):
        p.line(poly((x, 54), (x, 45 - x * 0.02), close=False), W * 0.9, CREAM)
    # A galloping horse with its jockey
    horse = poly(
        (66, 24), (74, 17), (80, 11), (81, 6), (83, 9), (86, 8), (93, 14), (98, 20), (96, 23), (89, 21),
        (84, 25), (81, 33), (86, 38), (95, 41), (97, 44), (93, 45), (83, 42), (76, 38),
        (73, 44), (78, 50), (76, 52), (69, 45), (62, 41), (46, 41),
        (38, 44), (28, 50), (17, 52), (16, 49), (26, 45), (32, 38),
        (32, 31), (26, 29), (16, 33), (10, 39), (13, 31), (22, 25), (32, 22), (48, 23))
    p.fill(horse, INK)
    p.fill(poly((40, 41), (44, 48), (42, 56), (39, 56), (40, 48), (36, 42)), INK)
    # Jockey: red and white silks, white breeches
    p.add(poly((54, 21), (60, 13), (66, 9), (69, 13), (63, 18), (60, 23)), RED, INK, W * 0.7)
    p.add(poly((54, 21), (60, 23), (64, 28), (60, 29), (55, 25)), CREAM, INK, W * 0.7)
    p.add(circle(70, 7, 3), SKIN, INK, W * 0.6)
    p.add("M67 6 Q70 1 73.5 5 L75 6 Z", RED, INK, W * 0.6)
    p.line(poly((67, 12), (75, 15), (83, 15), close=False), W * 0.6)
    return p


def harbour():
    p = Picture(100, 85)
    # Sea down to the quay, with a few waves
    p.fill("M0 0 L100 0 L100 62 L0 62 Z", BLUE)
    p.line("M4 14 Q8 11 12 14 M24 24 Q28 21 32 24 M80 10 Q84 7 88 10 M84 30 Q88 27 92 30"
           " M6 48 Q10 45 14 48 M84 50 Q88 47 92 50", W * 0.6, CREAM)
    # A steamer, bow towards us, in the water
    p.add("M44 64 L38 34 L76 34 L70 64 Q57 70 44 64 Z", CREAM)
    p.fill("M39 39 L75 39 L74 43 L40 43 Z", RED)
    p.add(rect(46, 20, 22, 14), CREAM)
    windows(p, 49, 24, 4, 1, 4.5, 0, 2.5, 3)
    p.add(rect(53, 8, 8, 12), YELLOW)
    p.fill(rect(53, 8, 8, 3), INK)
    p.fill("M57 7 Q52 1 60 -1 Q68 -3 64 2 Q62 4 57 7 Z", GREY)
    p.line("M40 62 Q46 66 52 64 M64 64 Q70 66 76 62", W * 0.7, CREAM)
    # The quay, with a crane and bollards
    p.fill(rect(0, 62, 100, 23), CREAM)
    p.line(poly((0, 62), (100, 62), close=False), W)
    p.line(poly((10, 80), (16, 36), (22, 80), close=False), W)
    p.line(poly((13, 58), (19, 58), close=False), W * 0.8)
    p.line(poly((16, 36), (34, 28), (34, 46), close=False), W)
    p.add(rect(31, 46, 6, 4), INK)
    p.add(poly((6, 36), (26, 36), (28, 40), (4, 40)), CREAM)
    for x in (48, 66, 84):
        p.add(rect(x, 66, 4, 4), INK)
    # Gulls
    p.line("M26 6 Q29 3 32 6 Q35 3 38 6 M80 18 Q82 16 84 18 Q86 16 88 18", W * 0.8, CREAM)
    return p


def cabin():
    p = Picture(100, 85)
    # Forest behind
    p.fill("M0 50 L0 34 L6 24 L12 34 L18 20 L26 34 L32 26 L40 34 L70 34 L76 22 L84 34 L90 26 L100 36 L100 50 Z",
           DARK_GREEN)
    # Meadow and the path
    p.fill("M0 48 Q50 42 100 46 L100 85 L0 85 Z", GREEN)
    p.fill("M44 60 Q48 72 34 85 L50 85 Q58 72 52 60 Z", "#d9c79a")
    # The red cabin, white corners, a white-framed window and a door
    p.add(poly((14, 28), (80, 28), (88, 38), (8, 38)), INK)
    p.add(rect(12, 38, 72, 24), RED)
    p.fill(rect(12, 38, 3, 24), CREAM)
    p.fill(rect(81, 38, 3, 24), CREAM)
    p.add(rect(22, 42, 16, 12), CREAM, INK, W * 0.8)
    p.add(rect(24, 44, 12, 8), LIGHT_BLUE, INK, W * 0.5)
    p.line(poly((30, 44), (30, 52), close=False), W * 0.8, CREAM)
    p.add(rect(46, 44, 10, 18), "#7c3a2a", INK, W * 0.8)
    p.add(rect(64, 42, 10, 10), CREAM, INK, W * 0.8)
    p.add(rect(66, 44, 6, 6), LIGHT_BLUE, INK, W * 0.5)
    p.add(rect(68, 20, 6, 9), RED)
    # A flag pole
    p.line(poly((92, 62), (92, 8), close=False), W)
    p.fill(rect(92, 8, 8, 5.4), BLUE)
    p.fill(rect(94.5, 8, 1.8, 5.4), YELLOW)
    p.fill(rect(92, 9.8, 8, 1.8), YELLOW)
    return p


def prison():
    p = Picture(100, 100)
    # Brick wall with a barred window
    p.fill(rect(0, 0, 100, 100), BRICK)
    for row in range(14):
        y = 50 + row * 7
        p.line(poly((0, y), (100, y), close=False), W * 0.6, "#e8b38c")
        off = 0 if row % 2 else 8
        for x in range(off, 100, 16):
            p.line(poly((x, y), (x, y + 7), close=False), W * 0.6, "#e8b38c")
    p.add(rect(12, 6, 76, 40), "#e6dfcf", INK, W * 1.4)
    p.fill(rect(16, 10, 68, 32), "#2e3644")
    for i in range(7):
        x = 20 + i * 10
        p.add(rect(x - 1.8, 8, 3.6, 36), CREAM, INK, W * 0.8)
    p.add(rect(14, 24, 72, 3), CREAM, INK, W * 0.8)
    return p


def hand():
    p = Picture(100, 50)
    # Dark sleeve, white cuff, and the hand pointing ahead
    p.add(rect(0, 14, 16, 26), INK)
    p.add(rect(16, 12, 7, 30), CREAM, INK, W)
    p.add("M23 16 L48 16 Q54 16 58 13 L92 13 Q98 13 98 17 Q98 21 92 21 L62 21 Q66 24 64 28"
          " Q68 30 66 34 Q69 37 64 40 L30 40 Q26 40 23 38 Z", SKIN)
    p.line("M62 21 L50 22 M64 28 L52 28 M66 34 L52 34 M48 16 Q46 20 50 22", W * 0.8)
    p.add("M93 14 Q96 14 96 17 Q96 19 93 19 L91 19 L91 14 Z", "#f6dcc0", INK, W * 0.5)
    return p


def go():
    # Tall, like square 1 itself; the letters go over the top part.
    p = Picture(100, 190)
    p.fill(rect(0, 0, 100, 190), BLUE)
    p.fill(poly((50, 72), (104, 190), (-4, 190)), YELLOW)
    p.line(poly((0, 176), (100, 176), close=False), W * 0.8)
    silhouette(p, 42, 176, 62, hat=True, step=0.6)
    silhouette(p, 60, 176, 54, skirt=True, step=-0.4)
    return p


BOXES = {
    "taxi": taxi,
    "station": station,
    "airport": airport,
    "inherited": inherited_lot,
    "cinema": cinema,
    "tivoli": tivoli,
    "racecourse": racecourse,
    "harbour": harbour,
    "cabin": cabin,
    "prison": prison,
    "hand": hand,
    "go": go,
}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, draw in BOXES.items():
        (OUT / f"{name}.svg").write_text(draw().svg())
        print(f"wrote {OUT / name}.svg")


if __name__ == "__main__":
    main()
