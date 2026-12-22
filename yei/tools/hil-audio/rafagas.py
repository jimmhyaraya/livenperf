#!/usr/bin/env python3
"""Rafagas aisladas en grabaciones WAV de 16 bits: de 1 a 24 muestras fuera de una onda que antes y despues es suave.
  rafagas.py CARPETA [CARPETA...]"""
import glob
import os
import sys
import wave

import numpy as np

for d in sys.argv[1:]:
    tot = 0
    fs_ = sorted(glob.glob(os.path.join(d, "*.wav")))
    for f in fs_:
        w = wave.open(f)
        fs, ch = w.getframerate(), w.getnchannels()
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, ch).astype(float)
        for c in range(ch):
            e = np.abs(np.diff(x[:, c], 2))
            k = np.nonzero(e > 5000)[0]
            if not len(k):
                continue
            for g in np.split(k, np.nonzero(np.diff(k) > 24)[0] + 1):
                a, b = g[0], g[-1] + 2
                al = np.concatenate([e[max(0, a - 150):max(0, a - 6)], e[b + 6:b + 150]])
                if b - a <= 26 and len(al) and e[g].max() > 8 * max(np.percentile(al, 99), 1):
                    tot += 1
                    print("%s canal %d muestra %d (%.1f ms, resto 48: %d, resto 480: %d) largo %d salto %d entorno %d"
                          % (os.path.basename(f), c, a, a * 1000 / fs, a % 48, a % 480, b - a, e[g].max(), np.percentile(al, 99)))
    print("%s: %d archivos, %d rafagas" % (d, len(fs_), tot))
