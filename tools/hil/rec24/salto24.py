#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Lo que pasa alrededor de un salto, en el teclado y en la referencia.

  salto24.py GRABACION.wav REF.s16 MS

Alinea la referencia por correlacion en una ventana de 300 ms, e imprime cada ms, de 20 antes a 20 despues: pico de la muestra a muestra
(diferencia) y RMS, en dBFS, de los dos."""
import sys

import numpy as np

from nivel24 import lee


def db(v):
    return 20 * np.log10(max(float(v), 1e-7))


def main(a):
    (f1, x), (f2, y) = lee(a[0]), lee(a[1])
    x, y, ms = x.mean(1), y.mean(1), float(a[2])
    e = np.arange(int(len(y) * f1 / f2)) * f2 / f1          # la referencia a la frecuencia del teclado
    y = np.interp(e, np.arange(len(y)), y)
    n, c = int(0.15 * f1), int(ms * f1 / 1000)
    p = x[max(0, c - n):c + n]
    mejor = (-2.0, 0)
    for d in range(0, int(0.06 * f1)):                      # (el teclado suena de 0 a 60 ms despues)
        i = max(0, c - n) - d
        if i < 0 or i + len(p) > len(y):
            continue
        q = y[i:i + len(p)]
        r = float(p @ q) / (float(np.linalg.norm(p) * np.linalg.norm(q)) + 1e-9)
        mejor = max(mejor, (r, d))
    r, d = mejor
    print("%s a %.1f ms: retraso %.1f ms, correlacion %.3f" % (a[0].split("/")[-1], ms, d * 1000 / f1, r))
    print("  ms     teclado: salto  rms    referencia: salto  rms")
    w = f1 // 1000
    for k in range(-20, 21):
        i = c + k * w
        u, v = x[i:i + w + 1], y[i - d:i - d + w + 1]
        print("  %+3d   %6.1f %6.1f       %6.1f %6.1f" % (k, db(np.abs(np.diff(u)).max()), db(np.sqrt((u ** 2).mean())),
                                                          db(np.abs(np.diff(v)).max()), db(np.sqrt((v ** 2).mean()))))


if __name__ == "__main__":
    main(sys.argv[1:])
