#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

"""Generates the player marker and building SVGs in resources/.

The markers mimic the translucent glass pieces of the original game
(blue car, yellow car, clear train, red train, green boat, orange airplane),
drawn in side view so they read well both top-down and in the tilted view.

Usage: python3 tools/gen_markers.py
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MARKERS = ROOT / "resources" / "markers"
BUILDINGS = ROOT / "resources" / "buildings"

# id -> (shape, fill, stroke)
PIECES = {
    "car_blue": ("car", "#1c3394", "#0c1a4f"),
    "car_yellow": ("car", "#f3c228", "#9a7410"),
    "train_clear": ("train", "#dfe9ef", "#7d93a1"),
    "train_red": ("train", "#c81f3c", "#6e0f1f"),
    "boat_teal": ("boat", "#12957a", "#08493c"),
    "plane_orange": ("plane", "#e2672b", "#7a3010"),
}

SHAPES = {
    "car": """
  <path class="body" d="M8,50 C8,40 14,36 26,34 L38,32 C45,19 56,13 70,13 C86,13 97,21 103,32 L110,34 C117,36 119,42 119,50 L119,54 L8,54 Z"/>
  <path class="glass" d="M44,32 C50,22 58,18 68,18 L68,32 Z M73,18 C84,18 92,24 97,32 L73,32 Z"/>
  <circle class="wheel" cx="31" cy="54" r="9"/><circle class="hub" cx="31" cy="54" r="3.5"/>
  <circle class="wheel" cx="96" cy="54" r="9"/><circle class="hub" cx="96" cy="54" r="3.5"/>
""",
    "train": """
  <rect class="body" x="16" y="7" width="15" height="6" rx="1.5"/>
  <rect class="body" x="19" y="11" width="9" height="18"/>
  <rect class="body" x="10" y="26" width="64" height="23" rx="7"/>
  <circle class="body" cx="46" cy="26" r="6"/>
  <rect class="body" x="70" y="14" width="36" height="35" rx="3"/>
  <rect class="body" x="66" y="9" width="44" height="7" rx="2"/>
  <rect class="glass" x="78" y="19" width="16" height="12" rx="2"/>
  <path class="body" d="M3,54 L11,40 L11,54 Z"/>
  <rect class="body" x="8" y="48" width="102" height="6" rx="2"/>
  <circle class="wheel" cx="26" cy="58" r="8"/><circle class="hub" cx="26" cy="58" r="3"/>
  <circle class="wheel" cx="46" cy="58" r="8"/><circle class="hub" cx="46" cy="58" r="3"/>
  <circle class="wheel" cx="66" cy="58" r="8"/><circle class="hub" cx="66" cy="58" r="3"/>
  <circle class="wheel" cx="94" cy="59" r="6"/><circle class="hub" cx="94" cy="59" r="2.5"/>
""",
    "boat": """
  <path class="body" d="M2,38 L118,38 L106,56 Q62,62 20,57 Z"/>
  <rect class="body" x="36" y="27" width="44" height="12" rx="2"/>
  <rect class="body" x="48" y="17" width="20" height="11" rx="2"/>
  <rect class="glass" x="52" y="20" width="12" height="4" rx="1"/>
  <rect class="body" x="84" y="31" width="14" height="8" rx="2"/>
  <rect class="body" x="20" y="31" width="12" height="8" rx="2"/>
  <line class="mast" x1="58" y1="17" x2="58" y2="5"/>
  <line class="mast" x1="98" y1="34" x2="108" y2="32"/>
  <line class="mast" x1="20" y1="34" x2="10" y2="32"/>
""",
    "plane": """
  <path class="body" d="M2,40 C18,31 58,29 98,30 L113,14 L119,15 L113,36 C82,44 40,46 2,40 Z"/>
  <path class="body" d="M46,38 L86,37 L68,60 L56,60 Z"/>
  <path class="body" d="M98,34 L118,31 L114,40 L100,40 Z"/>
  <ellipse class="glass" cx="30" cy="32" rx="11" ry="4.5"/>
  <path class="streak" d="M20,38 C40,35 70,34 100,33"/>
""",
}

TEMPLATE = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 122 68" width="122" height="68">
  <defs>
    <linearGradient id="shine" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#ffffff" stop-opacity="0.55"/>
      <stop offset="0.45" stop-color="#ffffff" stop-opacity="0.08"/>
      <stop offset="1" stop-color="#000000" stop-opacity="0.18"/>
    </linearGradient>
  </defs>
  <g>{shape}</g>
  <g fill="url(#shine)" stroke="none">{shine}</g>
</svg>
"""

HOUSE = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 40 40" width="40" height="40">
  <path d="M5,18 L20,5 L35,18 L35,36 L5,36 Z" fill="{fill}" stroke="{stroke}" stroke-width="2" stroke-linejoin="round"/>
  <path d="M5,18 L20,5 L35,18" fill="none" stroke="#ffffff" stroke-opacity="0.35" stroke-width="2"/>
</svg>
"""

# Wooden houses in the box: green, red and black.
HOUSES = {
    "house_green": ("#2f8f7a", "#17463c"),
    "house_red": ("#c0463a", "#5e1f19"),
    "house_black": ("#33363d", "#0e0f12"),
}


CLASS_ATTRS = {
    "body": 'fill="{fill}" fill-opacity="0.9" stroke="{stroke}" stroke-width="1.6" stroke-linejoin="round"',
    "glass": 'fill="#ffffff" fill-opacity="0.45" stroke="{stroke}" stroke-width="1"',
    "wheel": 'fill="{stroke}" fill-opacity="0.9"',
    "hub": 'fill="{fill}"',
    "mast": 'stroke="{stroke}" stroke-width="2" stroke-linecap="round"',
    "streak": 'fill="none" stroke="#2a1408" stroke-opacity="0.55" stroke-width="2.5"',
}


def inline_classes(shape: str, fill: str, stroke: str) -> str:
    # Plain presentation attributes render the same in Qt SVG, browsers and ImageMagick.
    for cls, attrs in CLASS_ATTRS.items():
        shape = shape.replace(f'class="{cls}"', attrs.format(fill=fill, stroke=stroke))
    return shape


def shine_overlay(shape: str) -> str:
    # Re-use the body outlines with the gradient fill for a glassy highlight.
    lines = [l for l in shape.strip().splitlines() if 'class="body"' in l]
    return "\n".join(l.replace(' class="body"', "") for l in lines)


def main() -> None:
    MARKERS.mkdir(parents=True, exist_ok=True)
    BUILDINGS.mkdir(parents=True, exist_ok=True)
    for name, (shape, fill, stroke) in PIECES.items():
        svg = TEMPLATE.format(shape=inline_classes(SHAPES[shape], fill, stroke), shine=shine_overlay(SHAPES[shape]))
        (MARKERS / f"{name}.svg").write_text(svg, encoding="utf-8")
    for name, (fill, stroke) in HOUSES.items():
        (BUILDINGS / f"{name}.svg").write_text(HOUSE.format(fill=fill, stroke=stroke), encoding="utf-8")


if __name__ == "__main__":
    main()
