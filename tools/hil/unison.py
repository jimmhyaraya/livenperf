#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""What UNISON costs on LIVEnPERF: two notes in POLY, the same two in UNISON and eight in POLY, with and without the drums.

  unison.py --jim-dijo-si [--salida unison] [--veces 3]        about 10 minutes
  unison.py --emulador livenperf.wasm --veces 1                tries the script (the emulator measures no load)

J-MINI, J-8 and J-PRO, the first three sounds of each. The chord is struck six times, 700 ms apart. Peak: the longest
block, % of the time it has. It SOUNDS and changes the live sound and its VOICE; it stores no preset."""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cargas as C  # noqa: E402
from targets import EmuTarget, FM1Target  # noqa: E402

VOICE, POLY, UNI = 37, 0, 3                                # (core.h P_VOICE, V_POLY, V_UNISON)
MOTORES = [(12, "J-MINI"), (27, "J-8"), (13, "J-PRO")]
CASOS = [("2 POLY", [48, 60], POLY), ("2 UNISON", [48, 60], UNI), ("8 POLY", C.OCHO, POLY)]


class Unison(C.Cargas):
    def caso(self, motor, nombre, k, caso, notas, voz, bateria):
        self.m.q.carga(motor, k)
        self.param(VOICE, voz)
        self.t.wait(1700)
        self.t.stats(clear=True)
        x = []
        for _ in range(6):
            self.m.notas(notas, 100)
            for _ in range(5):
                self.t.wait(100)
                x.append(self.lee())
            self.m.notas(notas, 0)
            self.t.wait(200)
        self.apunta("%s %s" % (nombre, self.m.tabla[motor][k]), caso, bateria, x, 0)

    def corre(self):
        try:
            for bateria in (0, 1):
                self.m.play(bool(bateria))
                for v in range(self.veces):
                    for motor, nombre in MOTORES:
                        for k in range(3):
                            for caso in (CASOS if v % 2 == 0 else CASOS[::-1]):
                                self.caso(motor, nombre, k, *caso, bateria)
                for _, nombre in MOTORES:
                    for caso, _, _ in CASOS:
                        f = [z for z in self.filas if z["que"].startswith(nombre + " ") and z["caso"] == caso and z["on"] == bateria]
                        print("%-7s %-9s drums %d  load %5.1f  peak %5.1f (top %5.1f)  core 2 %4.1f  voices %.1f  late %d  shed %d" % (
                            nombre, caso, bateria, *(sum(z[c] for z in f) / len(f) for c in ("carga", "pico")), max(z["pico"] for z in f),
                            sum(z["c1"] for z in f) / len(f), sum(z["voces"] for z in f) / len(f),
                            sum(z["late"] for z in f), sum(z["shed"] for z in f)), flush=True)
        finally:
            self.m.play(False)
            self.m.q.carga(14, 0)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--veces", type=int, default=3)
    a.add_argument("--salida", default="unison")
    o = a.parse_args()
    if not (o.emulador or o.jim_dijo_si):
        a.error("--emulador FILE or --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    print("INFO", t.info()["text"])
    c = Unison(t, o.canal, o.veces)
    try:
        c.corre()
    finally:
        if c.filas:
            with open(o.salida + ".csv", "w", newline="") as h:
                w = csv.DictWriter(h, fieldnames=list(c.filas[0]))
                w.writeheader()
                w.writerows(c.filas)
        c.m.filas = []
        c.m.cierra()


if __name__ == "__main__":
    main()
