#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LA's attacks (firmware/src/eng_la.c), LIVEnPERF's own: synthesised here (partials, noise, a plucked string),
no instrument's ROM and no recording. Eight short attacks of LA_LEN signed 8-bit samples at 22050 Hz (~93 ms),
pitched to C4 (261.63 Hz) where they have a pitch, each one scaled to the full 8-bit range and faded to 0 at its
end (the engine plays it once, at the note's pitch or near it).

  tools/gen_la_attacks.py firmware/src/la_attacks.h
"""
import math
import random
import sys

LEN, FS, F0 = 2048, 22050.0, 261.6256
NAMES = ["BRTH", "MLLT", "BELL", "PLCK", "HAMR", "SLAP", "BOW", "VOX"]
# 1: the attack follows the key fully (a pitched one); 0: half (noise and thumps keep their place better)
TRACK = [0, 1, 1, 1, 1, 0, 1, 1]


def env(i, a_ms, d_ms):
    """a fast rise over a_ms, then an exponential fall (d_ms to -60 dB)"""
    t = i / FS * 1000.0
    rise = min(1.0, t / a_ms) if a_ms > 0 else 1.0
    return rise * math.exp(-6.9 * t / d_ms)


def partials(spec, a_ms):
    """spec: (ratio to F0, amplitude, decay ms) each"""
    out = [0.0] * LEN
    rnd = random.Random(7)
    for r, a, d in spec:
        f, ph = F0 * r, rnd.random() * 2 * math.pi
        if f >= FS * 0.45:
            continue
        for i in range(LEN):
            out[i] += a * env(i, a_ms, d) * math.sin(2 * math.pi * f * i / FS + ph)
    return out


def onepole(x, fc, hp=False):
    k = 1.0 - math.exp(-2 * math.pi * fc / FS)
    y, s = [], 0.0
    for v in x:
        s += k * (v - s)
        y.append(v - s if hp else s)
    return y


def bandnoise(seed, lo, hi):
    rnd = random.Random(seed)
    n = [rnd.uniform(-1, 1) for _ in range(LEN)]
    return onepole(onepole(n, hi), lo, hp=True)


def breath():
    """a flute's or a pipe's chiff: air noise in a band, a quick swell and fall, a trace of the pitch under it"""
    n = bandnoise(1, 900.0, 4200.0)
    t = partials([(1, 0.25, 70), (2, 0.12, 50)], 8)
    return [(n[i] * 2.2 + t[i]) * env(i, 6, 75) for i in range(LEN)]


def mallet():
    """a wooden bar struck: the beam's partials (1, 3.93, 9.2) and a knock"""
    s = partials([(1, 1.0, 90), (3.93, 0.55, 35), (9.2, 0.25, 14)], 0.4)
    k = bandnoise(2, 300.0, 3000.0)
    return [s[i] + 0.6 * k[i] * env(i, 0.2, 6) for i in range(LEN)]


def bell():
    """a small bell: inharmonic partials, the higher ones shorter"""
    return partials([(0.56, 0.5, 92), (0.92, 0.6, 90), (1.0, 1.0, 92), (1.19, 0.5, 80), (1.71, 0.45, 70),
                     (2.0, 0.5, 66), (2.74, 0.35, 50), (3.0, 0.3, 46), (3.76, 0.25, 36), (4.07, 0.25, 32),
                     (5.43, 0.15, 22), (6.8, 0.1, 16)], 0.3)


def pluck():
    """a plucked string (Karplus-Strong at C4, a bright pick)"""
    p = int(round(FS / F0))
    rnd = random.Random(4)
    buf = [rnd.uniform(-1, 1) for _ in range(p)]
    buf = onepole(buf + buf, 6000.0)[p:]
    out = []
    for i in range(LEN):
        v = buf[i % p]
        nxt = buf[(i + 1) % p]
        buf[i % p] = 0.996 * 0.5 * (v + nxt)
        out.append(v)
    return [out[i] * env(i, 0.3, 160) for i in range(LEN)]


def hammer():
    """a hammer on a stretched string: slightly sharp partials, a trace of felt (2.4.1, Jim 2026-12-22: DIGI PIANO, the
    first sound of the first bank, was dirty: 15 bright partials read with a linear interpolation, and a felt thump
    nearly as loud as the string, which its reverb held for half a second)"""
    spec = [(n * math.sqrt(1 + 0.0001 * n * n), 1.0 / n ** 1.4, 160 / (1 + 0.3 * n)) for n in range(1, 11)]
    s = partials(spec, 1.0)
    k = bandnoise(5, 60.0, 900.0)
    return [s[i] + 0.06 * k[i] * env(i, 0.3, 10) for i in range(LEN)]


def slap():
    """a thump with a falling pitch and a click: a slapped string, a skin"""
    rnd = random.Random(6)
    out, ph = [], 0.0
    for i in range(LEN):
        t = i / FS
        f = 90.0 + 160.0 * math.exp(-t * 40.0)
        ph += 2 * math.pi * f / FS
        out.append(math.sin(ph) * env(i, 0.3, 80) + 0.5 * rnd.uniform(-1, 1) * env(i, 0.05, 3))
    return out


def bow():
    """a bow's rosin taking the string: noise combed at the pitch, swelling into the partials"""
    n = bandnoise(7, 200.0, 5000.0)
    p = FS / F0
    comb, d = [0.0] * LEN, int(round(p))
    for i in range(LEN):
        comb[i] = n[i] + (0.85 * comb[i - d] if i >= d else 0.0)
    s = partials([(k, 1.0 / k, 140) for k in range(1, 12)], 25)
    return [(0.35 * comb[i] * env(i, 4, 60) + 0.6 * s[i]) * min(1.0, i / FS * 1000 / 12) for i in range(LEN)]


def vox():
    """a sung 'ta': a click of breath, then a buzz through three formants (an 'ah')"""
    buzz, ph = [], 0.0
    for i in range(LEN):
        ph = (ph + F0 / FS) % 1.0
        buzz.append(1.0 - 2.0 * ph)
    out = [0.0] * LEN
    for fc, bw, g in ((730.0, 90.0, 1.0), (1090.0, 110.0, 0.5), (2440.0, 160.0, 0.25)):
        r = math.exp(-math.pi * bw / FS)
        c1, c2 = 2 * r * math.cos(2 * math.pi * fc / FS), -r * r
        y1 = y2 = 0.0
        for i in range(LEN):
            y = (1 - r) * buzz[i] + c1 * y1 + c2 * y2
            y2, y1 = y1, y
            out[i] += g * y
    n = bandnoise(8, 2000.0, 8000.0)
    return [out[i] * env(i, 15, 140) + 0.5 * n[i] * env(i, 0.5, 12) for i in range(LEN)]


def to_i8(x):
    fade = 256                                              # the last samples to 0 (no click where it stops)
    x = [v * (min(1.0, (LEN - 1 - i) / fade)) for i, v in enumerate(x)]
    m = max(abs(v) for v in x) or 1.0
    return [max(-127, min(127, int(round(v / m * 127)))) for v in x]


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "firmware/src/la_attacks.h"
    data = [to_i8(f()) for f in (breath, mallet, bell, pluck, hammer, slap, bow, vox)]
    with open(out, "w") as f:
        f.write("/* generated by tools/gen_la_attacks.py: LA's attacks (eng_la.c), synthesised, LIVEnPERF's own */\n")
        f.write("#pragma once\n#define LA_N %d\n#define LA_LEN %d\n" % (len(NAMES), LEN))
        f.write("#define LA_NAMES %s\n" % ", ".join('"%s"' % n for n in NAMES))
        f.write("static const uint8_t LA_TRACK[LA_N] = {%s};\n" % ", ".join(str(t) for t in TRACK))
        f.write("static const int8_t LA_DATA[LA_N][LA_LEN] = {\n")
        for n, d in zip(NAMES, data):
            f.write("    {/* %s */\n" % n)
            for i in range(0, LEN, 32):
                f.write("     " + ",".join("%d" % v for v in d[i:i + 32]) + ",\n")
            f.write("    },\n")
        f.write("};\n")


if __name__ == "__main__":
    main()
