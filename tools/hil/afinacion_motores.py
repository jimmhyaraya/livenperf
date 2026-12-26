#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Afinacion de motores en el equipo: C2, C4 y C6 de un preset, grabados por USB, contra la frecuencia esperada.

  afinacion_motores.py --jim-dijo-si --preset "9:INIT,27:INIT,28:INIT"        motor:nombre del preset (o motor:numero)
  afinacion_motores.py --emulador livenperf.wasm --preset "27:0"

Busca el pico mas fuerte hasta el armonico 8 y dice a que armonico corresponde y cuantos cents se aparta. Un preset con DETUNE,
CHORUS o UNISON se aparta por diseno: comparar con la misma corrida en el emulador del mismo sha. SUENA; cambia el sonido vivo."""
import argparse
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cpu_motores import Equipo  # noqa: E402
from targets import FS, EmuTarget, FM1Target  # noqa: E402


def pico(a, f0):
    """(frecuencia del pico mas fuerte entre 0,4 y 8,4 veces f0, nivel en dBFS)"""
    x = a.astype(float).mean(axis=1)
    x -= x.mean()
    n = len(x) * 8
    s = np.abs(np.fft.rfft(x * np.hanning(len(x)), n))
    lo, hi = int(0.4 * f0 * n / FS), min(int(8.4 * f0 * n / FS), len(s) - 2)
    k = lo + int(np.argmax(s[lo:hi]))
    y0, y1, y2 = np.log(s[k - 1:k + 2] + 1e-9)
    k += 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)
    return k * FS / n, 20 * math.log10(max(x.std(), 1e-3) / 32768)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--preset", required=True)
    a.add_argument("--notas", default="36,60,84")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar y cambia el sonido vivo: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    q = Equipo(t, o.canal, 1)
    try:
        print(t.info()["text"])
        tabla = dict(q.motores())
        for x in o.preset.split(","):
            e, p = x.split(":")
            e = int(e)
            if e not in tabla:
                print("motor %d: no esta" % e)
                continue
            i = int(p) if p.isdigit() else [n.strip().upper() for n in tabla[e]].index(p.strip().upper())
            if not q.carga(e, i):
                print("motor %d: no cargo el preset %d" % (e, i))
                continue
            for n in (int(v) for v in o.notas.split(",")):
                f0 = 440 * 2 ** ((n - 69) / 12)
                q.notas = [n]
                t.wait(200)
                t.midi(0x90 | q.ch, n, 100)
                t.wait(150)
                w = t.record(1000)
                q.silencio()
                t.wait(700)
                if w is None:
                    raise SystemExit("sin audio USB")
                f, nivel = pico(w, f0)
                r = f / f0
                h = max(1, round(r)) if r >= 0.75 else 0.5
                print("motor %2d %-12s nota %3d esperada %8.2f Hz  pico %8.2f Hz = armonico %-3s %+6.1f cents  %5.1f dBFS" % (
                    e, tabla[e][i], n, f0, f, h, 1200 * math.log2(r / h), nivel), flush=True)
    finally:
        q.silencio()
        t.midi(0xB0 | q.ch, 123, 0)
        t.close()


if __name__ == "__main__":
    main()
