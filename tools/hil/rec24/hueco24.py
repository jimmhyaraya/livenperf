#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Un hueco de cero exacto en la grabacion: al volver el sonido, la nota va por donde iria sin el hueco, o recien empieza?

  hueco24.py CARPETA_WAV REF/ref NNN:NOTA_MS:VUELVE_MS ...

Toma 80 ms desde que vuelve y los busca por correlacion en la referencia, a 0..400 ms de la nota (la edad con que vuelve). La edad
esperada es VUELVE - NOTA - retraso; cerca de 0 es que recien empieza. Tambien: el nivel cada 20 ms de los dos, las notas que siguen
(si caen a su hora) y los tramos de cero exacto entre la nota y la vuelta, con el nivel de lo que hay en medio."""
import glob
import os
import sys

import numpy as np

from nivel24 import lee


def db(x):
    return 20 * np.log10(np.sqrt((x ** 2).mean()) + 1e-7)


def abre(d, c, f1=None):
    f, x = lee([p for p in sorted(glob.glob(os.path.join(d, c + "-*"))) if p.endswith((".wav", ".s16"))][0])
    x = x.mean(1)
    if f1 and f1 != f:
        x = np.interp(np.arange(int(len(x) * f1 / f)) * f / f1, np.arange(len(x)), x)
    return f1 or f, x


def mejor(p, y, a, b):
    """la mejor correlacion de p en y, empezando entre a y b: (r, posicion)"""
    a, m = max(a, 0), (-2.0, 0)
    for i in range(a, min(b, len(y) - len(p))):
        q = y[i:i + len(p)]
        m = max(m, (float(p @ q) / (np.linalg.norm(p) * np.linalg.norm(q) + 1e-9), i))
    return m


def main(a):
    if len(a) < 3:
        raise SystemExit(__doc__)
    for q in a[2:]:
        c, t0, t1 = q.split(":")
        fs, x = abre(a[0], c)
        _, y = abre(a[1], c, fs)
        ms = lambda t: int(float(t) * fs / 1000)
        n0, v = ms(t0), ms(t1)
        print("%s: nota a %s, vuelve a %s" % (c, t0, t1))
        # el retraso de este WAV: una ventana 300 ms despues de la vuelta, o antes de la nota, la que mejor calce
        ret = max((mejor(x[i:i + ms(80)], y, i - ms(60), i + ms(5)) + (i,) for i in (v + ms(300), v + ms(900), n0 - ms(700), n0 - ms(1000))
                   if i > 0), key=lambda k: k[0])
        lat = (ret[2] - ret[1]) * 1000 / fs
        print("  retraso del WAV %.1f ms (correlacion %.3f)" % (lat, ret[0]))
        r, i = mejor(x[v:v + ms(80)], y, n0 - ms(5), n0 + ms(400))
        print("  vuelve con edad %.1f ms (correlacion %.3f); sin el hueco serian %.1f; recien tocada, 0" % ((i - n0) * 1000 / fs, r, (v - n0) * 1000 / fs - lat))
        ra, ia = mejor(x[v:v + ms(80)], y, n0 - ms(2), n0 + ms(8))
        re, ie = mejor(x[v:v + ms(80)], y, v - ms(lat + 4), v - ms(lat - 4))
        print("  correlacion con el ataque %.3f; con su punto esperado %.3f" % (ra, re))
        for n, k, z in (("grabacion", v, x), ("ref, esperado", v - ms(lat), y), ("ref, ataque", n0, y)):
            print("  %-14s" % n, " ".join("%6.1f" % db(z[k + ms(20 * j):k + ms(20 * j + 20)]) for j in range(10)))
        z, ini, tr = np.concatenate([[1], x[n0 - ms(200):v + ms(2)], [1]]) == 0, None, []
        for j, s in enumerate(z):
            if s and ini is None:
                ini = j
            elif not s and ini is not None:
                if j - ini > ms(3):
                    tr.append((ini - 1 + n0 - ms(200), j - 1 + n0 - ms(200)))
                ini = None
        print("  ceros exactos: " + ", ".join("%.1f a %.1f ms" % (p * 1000 / fs, u * 1000 / fs) for p, u in tr))
        for (_, p), (u, _) in zip(tr, tr[1:]):
            if u - p > ms(10):
                w = x[p:u]
                rr, ii = mejor(w[:ms(60)], y, p - ms(400), p + ms(50)) if u - p > ms(60) else (0, p)
                print("    en medio, %.1f a %.1f ms: %.1f dB; pico cada 10 ms %s; se parece a la referencia de %.1f ms (%.3f)" % (
                    p * 1000 / fs, u * 1000 / fs, db(w), " ".join("%.0f" % (20 * np.log10(np.abs(w[k:k + ms(10)]).max() + 1e-7))
                    for k in range(0, len(w) - ms(10) + 1, ms(10))), ii * 1000 / fs, rr))


if __name__ == "__main__":
    main(sys.argv[1:])
