#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Volumen de cada preset, y cuanto se aplasta su acorde de 4 voces a fondo (el barrido de casos24.py, casos NNN-p-*).

  nivel24.py CARPETA [REFERENCIA/ref]      CARPETA con NNN-p-*.wav, o con los .s16 de una referencia

Nota: DO a velocidad 100, 0,3 a 1,0 s. Acorde: 4 notas a velocidad 127, 1,5 a 2,4 s. En dB contra el pico maximo.
VOLUMEN: a mas de 6 dB de la mediana de las notas. TOPE: muestras seguidas iguales en la cresta (recorte), o crestas planas:
el pico del acorde a menos de 6 dB sobre su RMS. Con una referencia, tambien la diferencia de volumen contra ella."""
import glob
import os
import sys
import wave

import numpy as np


def lee(f):
    if f.endswith(".s16"):
        return 44100, np.fromfile(f, "<i2").reshape(-1, 2).astype(float) / 32768
    w = wave.open(f)
    return w.getframerate(), np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2).astype(float) / 32768


def db(x):
    return 20 * np.log10(max(float(x), 1e-6))


def rms(x, fs):                                     # el tramo de 200 ms mas fuerte: un ataque lento o un golpe corto valen igual
    p = np.cumsum(np.concatenate([[0.0], (x ** 2).mean(1)]))
    n = int(0.2 * fs)
    return np.sqrt(max((p[n:] - p[:-n]).max() / n, 0)) if len(p) > n else 0.0


def mide(f):
    fs, x = lee(f)
    x = x - x.mean(0)
    nota, ac = [x[int(a * fs):int(b * fs)] for a, b in ((0.3, 1.0), (1.5, 2.4))]
    pico = np.abs(ac).max()
    alto = np.abs(ac).max(1) > 0.97 * pico
    igual = (np.abs(np.diff(ac, axis=0)).max(1) < 1.5 / 32768) & alto[1:]
    corrida = largo = 0
    for v in igual:
        corrida = corrida + 1 if v else 0
        largo = max(largo, corrida)
    return db(rms(nota, fs)), db(np.abs(nota).max()), db(rms(ac, fs)), db(pico), largo + 1 if largo else 0


def main(a):
    if len(a) not in (1, 2):
        raise SystemExit(__doc__)
    fs = sorted(f for e in ("wav", "s16") for f in glob.glob(os.path.join(a[0], "*-p-*." + e)))
    m = {os.path.basename(f).rsplit(".", 1)[0]: mide(f) for f in fs}
    ref = {k: mide(os.path.join(a[1], k[:3] + ".s16")) for k in m} if len(a) == 2 else {}
    med = np.median([v[0] for v in m.values()])
    gan = np.median([m[k][0] - ref[k][0] for k in ref]) if ref else 0
    print("%d presets. Nota: mediana %.1f dB RMS, de %.1f a %.1f" % (len(m), med, min(v[0] for v in m.values()), max(v[0] for v in m.values())))
    n = 0
    for k, (nr, np_, ar, ap, lg) in m.items():
        av = []
        if abs(nr - med) > 6:
            av.append("VOLUMEN %+.1f" % (nr - med))
        if lg >= 4:
            av.append("TOPE %d muestras" % lg)
        elif ap > -9 and ap - ar < 6:
            av.append("TOPE cresta %.1f" % (ap - ar))
        if ref and abs(nr - ref[k][0] - gan) > 2:
            av.append("DISTINTO-DE-REF %+.1f" % (nr - ref[k][0] - gan))
        n += bool(av)
        print("%-34s nota %6.1f pico %6.1f | acorde %6.1f pico %6.1f  %s" % (k, nr, np_, ar, ap, "; ".join(av)))
    print("%d con aviso" % n)


if __name__ == "__main__":
    main(sys.argv[1:])
