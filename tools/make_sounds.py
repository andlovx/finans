#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

"""Makes the game's sounds, resources/sounds/*.wav, from scratch.

Every sound is synthesized here (sine tones with a few partials, filtered
noise, envelopes), so there is nothing to license and they can be made
again after a change. Only the standard library is used. The same seed
gives the same files.

    python3 -B tools/make_sounds.py
"""

import math
import os
import random
import struct
import wave

RATE = 44100
PEAK = 0.45  # loudest sample, of full scale: soft beside other programs
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "resources", "sounds")

rng = random.Random(1972)


def silence(seconds):
    return [0.0] * int(seconds * RATE)


def mix(into, sound, at=0.0, gain=1.0):
    """Adds `sound` into `into` from `at` seconds, growing it as needed."""
    start = int(at * RATE)
    if len(into) < start + len(sound):
        into.extend([0.0] * (start + len(sound) - len(into)))
    for i, s in enumerate(sound):
        into[start + i] += s * gain
    return into


def tone(freq, seconds, partials=((1, 1.0),), attack=0.005, decay=None, release=0.03):
    """A tone of `freq` Hz with (multiple, gain) partials. With `decay` it
    dies away exponentially (seconds to fall to about a third), like a bell
    or a struck note; otherwise it holds and fades out at the end."""
    n = int(seconds * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        s = 0.0
        for mult, gain in partials:
            s += gain * math.sin(2 * math.pi * freq * mult * t)
        env = min(1.0, t / attack) if attack > 0 else 1.0
        if decay:
            env *= math.exp(-t / decay)
        left = seconds - t
        if left < release:
            env *= max(0.0, left / release)
        out.append(s * env)
    return out


def glide(f0, f1, seconds, partials=((1, 1.0),), attack=0.01, release=0.08):
    """A tone sliding from f0 to f1 Hz."""
    n = int(seconds * RATE)
    out = []
    phase = [0.0] * len(partials)
    for i in range(n):
        t = i / RATE
        f = f0 * (f1 / f0) ** (t / seconds)
        s = 0.0
        for k, (mult, gain) in enumerate(partials):
            phase[k] += 2 * math.pi * f * mult / RATE
            s += gain * math.sin(phase[k])
        env = min(1.0, t / attack)
        left = seconds - t
        if left < release:
            env *= max(0.0, left / release)
        out.append(s * env)
    return out


def noise(seconds, cutoff, attack=0.002, decay=0.02, highpass=0.0):
    """Noise through a one-pole low-pass at `cutoff` Hz (and optionally a
    high-pass), with a quick attack and an exponential decay."""
    n = int(seconds * RATE)
    a = 1 - math.exp(-2 * math.pi * cutoff / RATE)
    h = 1 - math.exp(-2 * math.pi * highpass / RATE) if highpass > 0 else 0.0
    low = 0.0
    slow = 0.0
    out = []
    for i in range(n):
        t = i / RATE
        low += a * (rng.uniform(-1, 1) - low)
        s = low
        if h:
            slow += h * (s - slow)
            s -= slow
        env = min(1.0, t / attack) * math.exp(-t / decay)
        out.append(s * env)
    return out


def swish(seconds, cutoff):
    """Noise that swells and fades: paper sliding."""
    n = int(seconds * RATE)
    a = 1 - math.exp(-2 * math.pi * cutoff / RATE)
    low = 0.0
    out = []
    for i in range(n):
        x = i / n
        low += a * (rng.uniform(-1, 1) - low)
        out.append(low * math.sin(math.pi * x) ** 2)
    return out


def note(name):
    """Frequency of a note such as "A4" or "C#5"."""
    names = {"C": -9, "D": -7, "E": -5, "F": -4, "G": -2, "A": 0, "B": 2}
    semis = names[name[0]]
    rest = name[1:]
    if rest.startswith("#"):
        semis += 1
        rest = rest[1:]
    elif rest.startswith("b"):
        semis -= 1
        rest = rest[1:]
    octave = int(rest)
    return 440.0 * 2 ** ((semis + 12 * (octave - 4)) / 12)


BELL = ((1, 1.0), (2.0, 0.35), (3.0, 0.12), (4.2, 0.06))
MARIMBA = ((1, 1.0), (4.0, 0.25), (9.9, 0.05))
METAL = ((1, 1.0), (2.76, 0.5), (5.4, 0.25), (8.9, 0.12))
SOFT = ((1, 1.0), (2, 0.2), (3, 0.08))
BRASS = ((1, 1.0), (2, 0.6), (3, 0.4), (4, 0.25), (5, 0.12), (6, 0.06))


def dice():
    # The dice rattle in a hand and tumble out: short knocks, closer
    # together and softer towards the end.
    out = silence(0.05)
    t = 0.0
    for k in range(11):
        knock = mix(noise(0.05, 2400, decay=0.008, highpass=500),
                    tone(rng.uniform(900, 1500), 0.05, MARIMBA, attack=0.001, decay=0.01), gain=0.5)
        mix(out, knock, t, gain=1.0 - k * 0.06)
        t += rng.uniform(0.025, 0.06) if k < 6 else rng.uniform(0.05, 0.09)
    return out


def turn():
    # Your turn: two soft bell notes going up.
    out = []
    mix(out, tone(note("E5"), 0.9, BELL, decay=0.25), 0.0)
    mix(out, tone(note("A5"), 1.0, BELL, decay=0.3), 0.12)
    return out


def buy():
    # A purchase: a cash register's two bright coins.
    out = []
    mix(out, tone(1975, 0.5, METAL, attack=0.001, decay=0.07), 0.0, 0.8)
    mix(out, tone(2637, 0.7, METAL, attack=0.001, decay=0.12), 0.07)
    mix(out, noise(0.05, 6000, decay=0.01, highpass=2000), 0.0, 0.3)
    return out


def build():
    # Building: two knocks on wood.
    out = []
    for k, at in enumerate((0.0, 0.16)):
        knock = mix(tone(190 - 20 * k, 0.25, MARIMBA, attack=0.001, decay=0.04),
                    noise(0.08, 1500, decay=0.012), gain=0.6)
        mix(out, knock, at)
    return out


def deal():
    # A deal with the bank (loan, repayment, sale, deposit): a soft stamp
    # and a low marimba note.
    out = []
    mix(out, noise(0.08, 900, decay=0.015), 0.0, 0.8)
    mix(out, tone(note("G3"), 0.5, MARIMBA, attack=0.002, decay=0.12), 0.01)
    mix(out, tone(note("D4"), 0.5, MARIMBA, attack=0.002, decay=0.12), 0.09, 0.6)
    return out


def pay():
    # Money from one player to another: a few coins falling on a table.
    out = []
    t = 0.0
    for k in range(5):
        f = rng.uniform(2800, 4200) - k * 150
        mix(out, tone(f, 0.25, METAL, attack=0.001, decay=0.03), t, 0.9 - 0.12 * k)
        t += 0.05 + 0.02 * k
    return out


def card():
    # A card drawn: paper sliding off the pile, and a light tap.
    out = []
    mix(out, swish(0.28, 3500), 0.0, 1.2)
    mix(out, noise(0.05, 2500, decay=0.01, highpass=400), 0.24, 0.5)
    return out


def prison():
    # To prison: three low notes going down, and a door shutting.
    out = []
    for k, n in enumerate(("A3", "F3", "D3")):
        mix(out, tone(note(n), 0.5, SOFT, attack=0.01, decay=0.25), 0.18 * k, 0.8)
    mix(out, noise(0.2, 400, decay=0.05), 0.6, 1.2)
    mix(out, tone(70, 0.3, MARIMBA, attack=0.001, decay=0.06), 0.6, 0.8)
    return out


def free():
    # Out of prison by a card: a quick rise.
    out = []
    for k, n in enumerate(("D5", "F#5", "A5", "D6")):
        mix(out, tone(note(n), 0.5, BELL, decay=0.15), 0.07 * k, 0.7)
    return out


def prize():
    # A prize, an auction won, a card sold: a bright arpeggio.
    out = []
    for k, n in enumerate(("C5", "E5", "G5", "C6")):
        mix(out, tone(note(n), 0.8, BELL, decay=0.25), 0.09 * k, 0.7)
    mix(out, tone(note("C6") * 2, 0.6, METAL, attack=0.001, decay=0.1), 0.33, 0.25)
    return out


def bankrupt():
    # Bankrupt: two falling slides, the second longer.
    out = []
    mix(out, glide(note("G4"), note("E4"), 0.35, SOFT), 0.0, 0.8)
    mix(out, glide(note("E4"), note("A3"), 0.9, SOFT, release=0.3), 0.38, 0.8)
    return out


def fanfare():
    # The winner: a short brass fanfare ending on a held chord.
    out = []
    t = 0.0
    for n, length in (("G4", 0.14), ("G4", 0.14), ("C5", 0.5)):
        mix(out, tone(note(n), length, BRASS, attack=0.02, release=0.04), t, 0.5)
        t += length + 0.02
    for n in ("C5", "E5", "G5"):
        mix(out, tone(note(n), 1.1, BRASS, attack=0.03, release=0.5), t, 0.35)
    return out


SOUNDS = {
    "dice": dice,
    "turn": turn,
    "buy": buy,
    "build": build,
    "deal": deal,
    "pay": pay,
    "card": card,
    "prison": prison,
    "free": free,
    "prize": prize,
    "bankrupt": bankrupt,
    "fanfare": fanfare,
}


def write(name, samples):
    peak = max(abs(s) for s in samples) or 1.0
    scale = PEAK / peak
    # A few milliseconds of fade at both ends, against clicks.
    edge = int(0.004 * RATE)
    for i in range(min(edge, len(samples))):
        samples[i] *= i / edge
        samples[-1 - i] *= i / edge
    data = b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s * scale)) * 32767)) for s in samples)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data)


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, make in SOUNDS.items():
        samples = make()
        write(name, samples)
        print(f"{name}.wav: {len(samples) / RATE:.2f} s")


if __name__ == "__main__":
    main()
