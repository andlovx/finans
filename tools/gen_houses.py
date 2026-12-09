#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

"""Generates the house SVGs in resources/buildings.

(The pictures of the players' pieces are rendered from their 3D models:
finans --render-markers resources/markers; see docs/DEVELOPMENT.md.)

Usage: python3 tools/gen_houses.py
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILDINGS = ROOT / "resources" / "buildings"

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


def main() -> None:
    BUILDINGS.mkdir(parents=True, exist_ok=True)
    for name, (fill, stroke) in HOUSES.items():
        (BUILDINGS / f"{name}.svg").write_text(HOUSE.format(fill=fill, stroke=stroke), encoding="utf-8")


if __name__ == "__main__":
    main()
