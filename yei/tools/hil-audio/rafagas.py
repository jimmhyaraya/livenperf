#!/usr/bin/env python3
"""Rafagas aisladas: de 1 a 24 muestras fuera de una onda que antes y despues es suave. Las que tambien estan en la referencia
son del sonido (ondas cuadradas, golpes); interesan los casos con mas rafagas en la grabacion.
  rafagas.py GRABACIONES REFERENCIA/ref      (NNN-nombre.wav de 16 bits; NNN.s16 a 44,1 kHz estereo)"""
import glob
import os
import sys
import wave

import numpy as np


def lee(f):
    if f.endswith(".s16"):
        return 44100, np.fromfile(f, "<i2").reshape(-1, 2).astype(float)
    w = wave.open(f)
    return w.getframerate(), np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels()).astype(float)


def rafagas(f):
    fs, x = lee(f)
    out = []
    for c in range(x.shape[1]):
        e = np.abs(np.diff(x[:, c], 2))
        k = np.nonzero(e > 5000)[0]
        if not len(k):
            continue
        for g in np.split(k, np.nonzero(np.diff(k) > 24)[0] + 1):
            a, b = g[0], g[-1] + 2
            al = np.concatenate([e[max(0, a - 150):max(0, a - 6)], e[b + 6:b + 150]])
            p = max(np.percentile(al, 99), 1) if len(al) else 1e9
            if b - a <= 26 and e[g].max() > 8 * p:
                out.append((c, int(a), round(a * 1000 / fs, 2), int(b - a), int(e[g].max()), int(p)))
    return out


def main(gra, ref):
    n = 0
    for f in sorted(glob.glob(os.path.join(gra, "*.wav"))):
        s = os.path.join(ref, os.path.basename(f)[:3] + ".s16")
        if not os.path.exists(s):
            continue
        g, r = rafagas(f), rafagas(s)
        if len(g) > len(r):
            n += 1
            print("%s: %d en la grabacion, %d en la referencia" % (os.path.basename(f), len(g), len(r)))
            for q in g[:6]:
                print("    canal %d muestra %d (%.2f ms) largo %d salto %d entorno %d" % q)
    print("%d casos con mas rafagas en la grabacion" % n)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
