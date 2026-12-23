#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""WAVE's wavetables (firmware/src/eng_wave.c), LIVEnPERF's own: drawn here from harmonic recipes, no
instrument's ROM. Eight tables of eight frames, each frame one cycle of 128 signed 8-bit samples (the 8-bit
grain of the early wavetable synths), every frame band-limited to WT_H harmonics (so a note aliases only above
~900 Hz) and scaled to the full 8-bit range. Also WT_COMBO, the tone of WHEEL's COMBO registrations (je_organ.c).

  tools/gen_wavetables.py firmware/src/wave_tables.h shared/engines/je_organ_tables.h
"""
import math
import random
import sys

N_FR, LEN, H = 8, 128, 24
NAMES = ["BASIC", "RESO", "PWM", "SYNC", "VOCAL", "ORGAN", "BELL", "DIGI"]


def from_harm(amp, phase=None):
    """one cycle from harmonic amplitudes amp[1..H] (sines, or the given phases)"""
    out = []
    for i in range(LEN):
        x = 2 * math.pi * i / LEN
        out.append(sum(a * math.sin(n * x + (phase[n] if phase else 0.0)) for n, a in enumerate(amp) if n and a))
    return out


def band_limit(cycle):
    """a time-domain cycle (LEN points) cut to H harmonics (DFT)"""
    amp, ph = [0.0] * (H + 1), [0.0] * (H + 1)
    for n in range(1, H + 1):
        re = sum(v * math.cos(2 * math.pi * n * i / LEN) for i, v in enumerate(cycle))
        im = sum(v * math.sin(2 * math.pi * n * i / LEN) for i, v in enumerate(cycle))
        amp[n] = 2 * math.hypot(re, im) / LEN
        ph[n] = math.atan2(re, im)
    return from_harm(amp, ph)


def basic(t, f):
    """sine, triangle, tri + saw, saw, saw + square, square, pulse 25 %, pulse 12 %"""
    a = [0.0] * (H + 1)
    if f == 0:
        a[1] = 1
        return from_harm(a)
    tri = [0.0] * (H + 1)
    saw = [0.0] * (H + 1)
    sq = [0.0] * (H + 1)
    for n in range(1, H + 1):
        saw[n] = 1 / n
        if n % 2:
            tri[n] = (8 / math.pi ** 2) * (-1) ** ((n - 1) // 2) / n ** 2
            sq[n] = 1 / n
    if f in (6, 7):
        w = 0.25 if f == 6 else 0.125
        return band_limit([1.0 if i < w * LEN else -w / (1 - w) for i in range(LEN)])
    mix = {1: (tri, None, 0), 2: (tri, saw, 0.5), 3: (saw, None, 0), 4: (saw, sq, 0.5), 5: (sq, None, 0)}[f]
    x, y, k = mix
    return from_harm([(1 - k) * x[n] + (k * y[n] if y else 0) for n in range(H + 1)])


def reso(t, f):
    """a soft saw with a resonant peak climbing from the 2nd to the 22nd harmonic"""
    hc = 2 + t * 20
    return from_harm([0 if n == 0 else 0.25 / n + math.exp(-((n - hc) / 1.4) ** 2) for n in range(H + 1)])


def pwm(t, f):
    """a pulse from 50 % down to 6 %"""
    w = 0.5 - t * 0.44
    return band_limit([1.0 if i < w * LEN else -w / (1 - w) for i in range(LEN)])


def sync(t, f):
    """a saw hard-synced to the cycle, its own frequency 1x .. 4.5x"""
    r = 1 + t * 3.5
    return band_limit([2 * ((i / LEN * r) % 1.0) - 1 for i in range(LEN)])


VOWELS = {"A": (730, 1090, 2440), "E": (530, 1840, 2480), "I": (270, 2290, 3010), "O": (570, 840, 2410),
          "U": (300, 870, 2240)}


def vocal(t, f):
    """vowels sung at ~180 Hz: A, A-E, E, E-I, I, O, U, a darker U"""
    seq = [("A", "A", 0), ("A", "E", 0.5), ("E", "E", 0), ("E", "I", 0.5), ("I", "I", 0), ("O", "O", 0),
           ("U", "U", 0), ("U", "U", 0)]
    v0, v1, k = seq[f]
    fmt = [VOWELS[v0][j] * (1 - k) + VOWELS[v1][j] * k for j in range(3)]
    f0 = 180 if f < 7 else 150
    a = [0.0] * (H + 1)
    for n in range(1, H + 1):
        hz = n * f0
        a[n] = sum(g * math.exp(-((hz - fm) / bw) ** 2) for fm, bw, g in zip(fmt, (90, 120, 160), (1.0, 0.7, 0.35)))
        a[n] += 0.04 / n
    return from_harm(a)


def organ(t, f):
    """drawbar-like registrations of the harmonics 1 2 3 4 6 8 (and 5 for a reedy one)"""
    regs = [{1: 1}, {1: 1, 2: 0.7}, {1: 1, 3: 0.7}, {1: 1, 2: 0.7, 3: 0.7}, {1: 1, 2: 0.7, 4: 0.6, 8: 0.4},
            {1: 0.8, 3: 0.8, 5: 0.6, 7: 0.4}, {1: 1, 2: 0.8, 3: 0.8, 4: 0.7, 6: 0.6, 8: 0.6},
            {2: 1, 3: 0.8, 4: 0.8, 6: 0.7, 8: 0.7, 12: 0.5, 16: 0.4}]
    a = [0.0] * (H + 1)
    for n, v in regs[f].items():
        a[n] = v
    return from_harm(a)


def bell(t, f):
    """a fundamental under bright groups of high partials that move up and thin out"""
    a = [0.0] * (H + 1)
    a[1] = 1.0
    groups = [(5, 9), (6, 11), (7, 13), (9, 15), (11, 17), (13, 19), (15, 21), (17, 23)]
    for n in groups[f]:
        a[n] = 0.8
        a[n - 1] = a[n + 1] = 0.3
    a[3] = 0.4 * (1 - t)
    return from_harm(a)


def digi(t, f):
    """seeded random spectra, sparse to dense: the metallic digital sound"""
    rnd = random.Random(1983 + f)
    a = [0.0] * (H + 1)
    a[1] = 0.6
    for _ in range(3 + f * 2):
        n = rnd.randint(2, H)
        a[n] = rnd.uniform(0.3, 1.0)
    ph = [rnd.uniform(0, 2 * math.pi) for _ in range(H + 1)]
    return from_harm(a, ph)


TABLES = [basic, reso, pwm, sync, vocal, organ, bell, digi]


def frame(fn, f):
    c = fn(f / (N_FR - 1), f)
    m = sum(c) / len(c)
    c = [v - m for v in c]
    pk = max(abs(v) for v in c) or 1.0
    return [max(-127, min(127, int(round(v * 127 / pk)))) for v in c]


COMBO = {1: 1.0, 2: 0.12, 3: 0.33, 4: 0.06, 5: 0.2, 6: 0.03, 7: 0.14}   # WHEEL's COMBO registrations' tone (je_organ.c)


def combo_wave():
    """the transistor organ's buzz for WHEEL's COMBO registrations: a soft square with a little evenness, 7
    harmonics (read only below ~3 kHz: no aliasing), 1024 points as SINE"""
    c = [sum(a * math.sin(n * 2 * math.pi * i / 1024) for n, a in COMBO.items()) for i in range(1024)]
    pk = max(abs(v) for v in c)
    return [int(round(v * 32767 / pk)) for v in c]


def main(out):
    L = ["/* generated by tools/gen_wavetables.py: WAVE's wavetables (eng_wave.c), LIVEnPERF's own (harmonic recipes,",
         f" * no instrument's ROM): {len(TABLES)} tables x {N_FR} frames x {LEN} signed 8-bit samples, {H} harmonics at most */",
         "#pragma once", "#include <stdint.h>", f"#define WT_N {len(TABLES)}", f"#define WT_FR {N_FR}",
         f"#define WT_LEN {LEN}", "#define WT_NAMES " + ", ".join(f'"{n}"' for n in NAMES),
         f"static const int8_t WT_DATA[WT_N][WT_FR][WT_LEN] = {{"]
    for k, fn in enumerate(TABLES):
        L.append(f"    {{   /* {k} {NAMES[k]} */")
        for f in range(N_FR):
            c = frame(fn, f)
            L.append("        {" + ", ".join(map(str, c[:32])) + ",")
            for j in range(32, LEN, 32):
                L.append("         " + ", ".join(map(str, c[j:j + 32])) + ("}," if j + 32 >= LEN else ","))
        L.append("    },")
    L.append("};")
    with open(out, "w") as fh:
        fh.write("\n".join(L) + "\n")


def combo(out):
    """(2.6) the organ's: shared/engines/je_organ_tables.h"""
    cw = combo_wave()
    L = ["/* SPDX-License-Identifier: GPL-3.0-only", " * Copyright (C) 2026 Jimmhy Araya */",
         "/* generated by tools/gen_wavetables.py combo(): je_organ.c's combo tone, a soft square of 7 harmonics, one cycle of",
         " * 1024 Q15 samples, peak-normalised. LIVEnPERF's own recipe, no instrument's ROM */",
         "#ifndef JE_ORGAN_TABLES_H", "#define JE_ORGAN_TABLES_H",
         "static const int16_t WT_COMBO[1024] = {"]
    for j in range(0, 1024, 16):
        L.append("    " + ", ".join(map(str, cw[j:j + 16])) + ",")
    L += ["};", "#endif"]
    with open(out, "w") as fh:
        fh.write("\n".join(L) + "\n")


if __name__ == "__main__":
    main(sys.argv[1])
    if len(sys.argv) > 2:
        combo(sys.argv[2])
