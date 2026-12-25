#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""--lista pausas: cuanto tarda cada nota que sigue a un silencio, y cuanto dura cada escritura.

  pausas24.py GRABACION REF     (las carpetas que dejaron graba24.py graba y ref, con registro.json, casos/ y ref/)

Demora: primer ms sobre -60 dBFS desde el envio real, menos la de la referencia. Escrituras: marcas 5 y 6 (objeto y duracion) y 10
(que ajuste cambio, TEST-PROTOCOL.txt)."""
import glob
import json
import os
import sys

import numpy as np

from nivel24 import lee

US = (1 << 32) // 24 + 1                                    # (la vuelta del reloj del equipo)


def primero(fs, x, ms, tope=1000):
    a = int(ms * fs / 1000)
    v = np.flatnonzero(np.abs(x[a:a + tope * fs // 1000]).max(1) > 1e-3)
    return v[0] * 1000 / fs if len(v) else None


def callado(fs, x, ms, n=200):
    a = int(ms * fs / 1000)
    return np.abs(x[max(0, a - n * fs // 1000):a]).max(initial=0) < 2.5e-4


def main(a):
    if len(a) != 2:
        raise SystemExit(__doc__)
    reg, malas, total = json.load(open(os.path.join(a[0], "registro.json"))), 0, 0
    for c in reg["casos"]:
        fs, x = lee(glob.glob(os.path.join(a[0], c["id"] + "-*.wav"))[0])
        fr, y = lee(os.path.join(a[1], "ref", c["id"] + ".s16"))
        ev = [q.split() for q in open(os.path.join(a[1], "casos", c["id"] + ".txt"), encoding="ascii")][1:]
        ev = [q for q in ev if q[1] in ("note_on", "note_off", "cc")]
        print("%s-%s" % (c["id"], c["nombre"]))
        for q in ev:
            t = float(q[0])
            if q[1] != "note_on" or not callado(fr, y, t):
                continue
            real = min(c["reales_ms"] or [t], key=lambda r: abs(r - t))
            d, e = primero(fs, x, real), primero(fr, y, t)
            total += 1
            mal = d is None or d - (e or 0) > 60
            malas += mal
            print("  nota a %7.0f ms: %s%s" % (t, "NO SUENA en 1 s" if d is None else "%.0f ms (referencia %.0f)" % (d, e or 0),
                                               "  <-- TARDE" if mal else ""))
        abierta = {}
        for tipo, cod, us in c.get("marcas", []):
            if tipo == 10:
                print("  ajuste cambiado, codigo %d (0x%x)" % (cod, cod))
            elif tipo == 5:
                abierta[cod] = us
            elif tipo == 6 and cod in abierta:
                print("  escritura del objeto %d: %.1f ms" % (cod, (us - abierta.pop(cod)) % US / 1000))
    print("TOTAL %d notas tras silencio, %d tarde" % (total, malas))


if __name__ == "__main__":
    main(sys.argv[1:])
