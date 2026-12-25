#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""ceros.py TOMA.wav ...: exact zeros (both channels) of 0.3 to 60 ms with sound right before and after; writes nothing"""
import sys
import wave

import numpy as np

MIN_MS, CERCA_MS, NIVEL = 0.3, 5.0, 60                     # (what counts as sound: a peak of 60 of 32,767 in the 5 ms at each side)
total = 0
for f in sys.argv[1:]:
    with wave.open(f, "rb") as w:
        fs, x = w.getframerate(), np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels())
    z = np.concatenate(([0], (x == 0).all(axis=1).view(np.int8), [0]))
    d = np.diff(z)
    c, hay = int(CERCA_MS * fs / 1000), 0
    for i, k in zip(np.flatnonzero(d == 1), np.flatnonzero(d == -1)):
        if not MIN_MS * fs < (k - i) * 1000 < 60 * fs or i < c or k + c > len(x):
            continue
        a, b = np.abs(x[i - c:i].astype(int)).max(), np.abs(x[k:k + c].astype(int)).max()
        if min(a, b) >= NIVEL:
            hay += 1
            print("  %.4f s: %d samples, %.2f ms; peak before %d, after %d; jump in %d, out %d" % (
                i / fs, k - i, (k - i) * 1000 / fs, a, b, np.abs(x[i - 1]).max(), np.abs(x[k]).max()))
    print("%s: %d" % (f, hay))
    total += hay > 0
print("takes with zeros: %d of %d" % (total, len(sys.argv) - 1))
