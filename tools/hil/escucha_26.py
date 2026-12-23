#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF 2.6: una pasada de unos 2 minutos para que una persona escuche con audifonos si hay clics, golpes o cortes.

  escucha_26.py --jim-dijo-si                   (o --emulador livenperf.wasm para probar el guion)

SUENA y cambia el sonido vivo; no escribe presets ni bancos. La pantalla muestra el sonido de cada parte."""
import argparse

from cpu_motores import CC_EFECTO, CC_PUNCH, NFX
from medicion_26 import OCHO, PUNCH, Medidor
from targets import EmuTarget, FM1Target

A = [[48, 55, 60, 64], [45, 52, 57, 60], [41, 48, 53, 57], [43, 50, 55, 59]]
AGUDAS = [[72], [76], [79], [84], [88], [91], [96]]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    m = Medidor(t, 1, "escucha-26")
    t.stats(clear=True)

    def toca(acordes, ms, cola=500):
        for x in acordes:
            m.notas(x, 100)
            t.wait(ms)
            m.notas(x, 0)
            t.wait(cola)

    def caso(n, son, motor):
        x = m.busca(son, motor)
        print("%d  %s" % (n, son), flush=True)
        t.wait(1500)
        if x:
            m.q.carga(*x)
        t.wait(1000)

    try:
        caso(1, "RAIN PLUCK", 14)
        toca(A, 900)
        caso(2, "LOW MIST", 14)
        toca(A[:2] + [OCHO], 2200, 800)
        caso(3, "E-PIANO", 27)
        toca(A, 1300)
        caso(4, "SYNC SWEEP", 13)
        toca(AGUDAS, 700, 80)
        caso(5, "SHINE PAD", 28)
        toca(A[:2] + [OCHO], 2200, 800)
        caso(6, "XMOD BASS", 27)
        toca([[36], [36], [43], [41], [36], [48]], 450, 120)
        caso(7, "RAIN PLUCK", 14)
        m.play(True)
        toca(A * 2, 1100, 200)
        for fx in ("GATE", "AUTO-PAN", "KILL MID"):
            print("   PUNCH", fx, flush=True)
            m.q.cc(CC_EFECTO, (PUNCH[fx] * 128 + NFX - 1) // NFX)
            m.notas(A[0], 100)
            t.wait(1500)
            m.q.cc(CC_PUNCH, 127)
            t.wait(2500)
            m.q.cc(CC_PUNCH, 0)
            t.wait(1500)
            m.notas(A[0], 0)
            t.wait(500)
        m.play(False)
        t.wait(1500)
        s = t.stats()
        print("contadores:", {k: s.get(k) for k in ("late", "shed", "given_up", "crashes")})
        x = m.busca("E-PIANO", 27)
        if x:
            m.q.carga(*x)
    finally:
        m.filas = []
        m.cierra()


if __name__ == "__main__":
    main()
