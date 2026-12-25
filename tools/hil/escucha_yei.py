#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Yei Edition: una pasada corta (unos 2 minutos) para que una persona escuche con audifonos si hay clics o cortes.

  escucha_yei.py --serie /dev/cu.usbmodemXXXX --puerto Felucca

SUENA y cambia el sonido vivo. El caso 8 cambia SPEAKER EQ (un ajuste que el equipo guarda) y lo deja como estaba.
Al final queda puesto J-OBX Wide Pad."""
import argparse
import sys
import time

from medicion_yei import CUENTA, P, Yei

P.update({"SPRD": 95, "E6": 109})                         # (core.h 0.6.6)
EQ = 9                                                    # (editor_menu.c: MI_LOWCUT)


def acorde(y, ns, s, v=100, cola=0.6):
    for n in ns:
        y.nota(n, v)
    time.sleep(s)
    for n in ns:
        y.nota(n, 0)
    time.sleep(cola)


def eq(y, v):
    a = y.pide(73, [EQ, (v + 8192) & 127, (v + 8192) >> 7])
    if a[0] not in (0, 4):
        print("SPEAKER EQ rc", a[0])


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--serie", required=True)
    p.add_argument("--puerto", default="Felucca")
    p.add_argument("--canal", type=int, default=1)
    a = p.parse_args()
    y = Yei(a.puerto, a.serie, a.canal)
    s0 = y.status()
    d = y.pide(72, [EQ])
    eq0 = (d[3] | d[4] << 7) - 8192                       # (MENU_DESC: index, id, kind, value, min, max, name)
    if d[1] != EQ or b"SPEAKER EQ" not in bytes(d[9:]):
        sys.exit("El ajuste %d no es SPEAKER EQ" % EQ)
    C1, C2, C3 = [48, 55, 60, 64, 67, 72], [45, 52, 57, 60, 64, 69], [41, 48, 53, 57, 60, 65]
    grande = [48, 52, 55, 59, 62, 65, 69, 72]

    def caso(n, texto, e, pr):
        y.carga(e, pr)
        s = y.status()
        print("%d  %s: %s %s" % (n, texto, s["engine"], s["preset"]), flush=True)
        time.sleep(2)

    def barre(k, ida, segundos=5.0):
        antes, t = y.lee(k), time.monotonic()
        while time.monotonic() - t < segundos:
            x = (time.monotonic() - t) / segundos * 2 * ida
            x = int(127 * (x % 2 if x % 2 < 1 else 2 - x % 2))
            y.pon(k, x)
            time.sleep(0.03)
        y.pon(k, antes)

    try:
        caso(1, "acordes", 17, 0)
        for c in (C1, C2, C3, grande):
            acorde(y, c, 2.0)
        caso(2, "SPREAD y DRIVE girando con un acorde", 17, 0)
        for n in C1:
            y.nota(n, 100)
        barre("SPRD", 2)
        barre("E6", 2)
        for n in C1:
            y.nota(n, 0)
        time.sleep(1)
        caso(3, "acordes grandes", 14, 2)
        for c in (C1, C2, grande):
            acorde(y, c, 1.8)
        caso(4, "notas agudas", 20, 40)
        for n in (72, 76, 79, 84, 88, 91, 96):
            acorde(y, [n], 0.8, cola=0.1)
        time.sleep(1)
        caso(5, "notas agudas", 15, 0)
        for n in (72, 76, 79, 84, 88, 91, 96):
            acorde(y, [n], 1.0, cola=0.1)
        time.sleep(1)
        caso(6, "graves y agudas", 16, 12)
        for c in ([24, 31], [36, 43], [84, 91], [96, 100]):
            acorde(y, c, 2.0)
        caso(7, "acordes grandes", 19, 13)
        for c in (C1, C3, grande):
            acorde(y, c, 2.5)
        caso(8, "SPEAKER EQ cambiando con un acorde", 19, 13)
        for n in C2:
            y.nota(n, 100)
        time.sleep(1.5)
        for v in (0, 1, 0, 2, 1, eq0):
            eq(y, v)
            time.sleep(1.2)
        for n in C2:
            y.nota(n, 0)
        time.sleep(2)
    finally:
        eq(y, eq0)
        for n in range(24, 101):
            y.nota(n, 0)
        y.carga(19, 13)
    s = y.status()
    print("Fin:", {k: s[k] - s0[k] for k in CUENTA}, "queda en", s["engine"], s["preset"])


if __name__ == "__main__":
    main()
