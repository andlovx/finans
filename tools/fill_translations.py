#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

"""Fills src/app/i18n/finans_<code>.ts with the translations in
tools/translations/<code>.py (a TEXTS table from English source text to the
translation), for every language that has both.

Run after `cmake --build <dir> --target update_translations` has added new
strings. Strings without an entry are left unfinished for Qt Linguist and
listed; give language codes to fill only those.
"""
import importlib.util
import re
import sys
from pathlib import Path
from xml.sax.saxutils import escape, unescape

# The tables are read, not imported for keeps: leave no __pycache__ behind.
sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parent.parent
I18N = ROOT / "src" / "app" / "i18n"
TABLES = Path(__file__).resolve().parent / "translations"

# One <message>: the match must not run on into the next one. Entries that
# lupdate marked vanished or obsolete are left alone.
MESSAGE = re.compile(
    r"(<source>)(.*?)(</source>(?:(?!</message>).)*?<translation)( type=\"(\w+)\")?(>)(.*?)(</translation>)", re.S)


def table(code: str) -> dict:
    spec = importlib.util.spec_from_file_location(f"translations_{code}", TABLES / f"{code}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.TEXTS


def fill(code: str) -> int:
    ts = I18N / f"finans_{code}.ts"
    texts = table(code)
    text = ts.read_text(encoding="utf-8")
    missing = []

    def repl(m: re.Match) -> str:
        if m.group(5) in ("vanished", "obsolete"):
            return m.group(0)
        source = unescape(m.group(2), {"&apos;": "'", "&quot;": '"'})
        translation = texts.get(source)
        if translation is None:
            missing.append(source)
            return m.group(0)
        return f"{m.group(1)}{m.group(2)}{m.group(3)}>{escape(translation)}{m.group(8)}"

    ts.write_text(MESSAGE.sub(repl, text), encoding="utf-8")
    for s in missing:
        print(f"{code}: untranslated: {s}", file=sys.stderr)
    return len(missing)


def main() -> int:
    codes = sys.argv[1:] or sorted(p.stem for p in TABLES.glob("*.py")
                                   if (I18N / f"finans_{p.stem}.ts").exists())
    for code in codes:
        fill(code)
    return 0


if __name__ == "__main__":
    sys.exit(main())
