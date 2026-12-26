#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.7's NOTES (GLO > PLAY: SAFE, NORMAL, MAX) by USB, and what each lets through: 8 notes with the live song's
drums playing.

  modos_27.py --jim-dijo-si --lee                          the mode the unit has
  modos_27.py --jim-dijo-si --pone NORMAL                  sets it (backup object 10: written with the settings)
  modos_27.py --jim-dijo-si --casos SAFE,NORMAL,MAX        each case in each mode, in turns; about 4 minutes with --veces 2
  modos_27.py --jim-dijo-si --casos NADA                   the same cases in a version without NOTES (2.6.2)
  modos_27.py --emulador livenperf.wasm --casos NORMAL     tries the script

The cases: J-106 RAIN PLUCK and J-8 E-PIANO plain, LOOP 8, KILL MID, AUTO-PAN; J-PRO and J-OBX, three sounds each, plain; J-CZ1's three heaviest;
FREEZE with the REV send at 127 on RAIN PLUCK and on J-PRO's middle one. voces: the most that sounded at once; with the mode's
limit below 8 it is lower by design, and "limite" is how many it held back. shed: let go by the load, never by design.
It SOUNDS and changes the live sound. At the end the mode it found is back, and it checks it."""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cpu_motores import BLOQUE_US, CC_EFECTO, CC_PUNCH, NFX  # noqa: E402
from medicion_26 import OCHO, PUNCH, Medidor  # noqa: E402
from targets import EmuTarget, FM1Target, TargetError  # noqa: E402

MODOS = {"NORMAL": 0, "SAFE": 1, "MAX": 2}                 # (lnp_load.h, as stored)
MIDI, B = 10, 38                                           # (project.c midi_part_fill: bits 6, 7 of its byte 2 x 16 + 6)
DEF = bytes(32) + bytes([1, 2, 3, 10 | 128, 2, 0, 0, 0])   # (MIDI_SET_DEF: the object is listed only when it is not this)
FREEZE = 23
CZ1 = ("SYN CLAV 1", "SOFT ORGAN", "SITAR")               # (J-CZ1's heaviest, where the version has them)
CC_REV = 91
SETLIST, EFECTO = 40, 7                                     # (lnp_set.rsv[2]: bits 2 to 6, the PUNCH effect chosen, saved by itself)


class Modos:
    def __init__(self, t, canal, salida):
        self.t, self.m, self.salida = t, Medidor(t, canal, salida), salida

    def parte(self):
        it = [x for x in self.t.bk_list()[1] if x["id"] == MIDI]
        b = bytes(self.t.bk_read(it[0])) if it else DEF
        if len(b) != len(DEF):
            raise TargetError("the MIDI part: %d bytes" % len(b))
        return b

    def lee(self):
        k = self.parte()[B] >> 6
        return [n for n, v in MODOS.items() if v == k][0]

    def pone(self, modo):
        b = bytearray(self.parte())
        if b[B] >> 6 != MODOS[modo]:
            b[B] = b[B] & 63 | MODOS[modo] << 6
            rc = self.t.bk_write(MIDI, bytes(b))
            self.t.wait(2500)
            if rc or self.parte() != bytes(b):
                raise TargetError("NOTES %s: rc %d" % (modo, rc))
        print("NOTES: %s" % self.lee(), flush=True)

    def sonidos(self):
        m, x = self.m, []
        for son, e in (("RAIN PLUCK", 14), ("E-PIANO", 27)):
            if m.busca(son, e):
                x += [(son, m.busca(son, e), c, f, None) for c, f in [("plain", None)] + [(k, PUNCH[k]) for k in ("LOOP 8", "KILL MID", "AUTO-PAN")]]
        for e in (13, 28):
            ns = m.tabla.get(e, [])
            x += [("%s" % ns[k], (e, k), "plain", None, None) for k in dict.fromkeys((len(ns) // 4, len(ns) // 2, len(ns) * 3 // 4)) if ns]   # (the first and the last of J-PRO: mono)
        x += [(son, (e, ns.index(son)), "plain", None, None) for e, ns in m.tabla.items() if "SYN CLAV 1" in ns for son in CZ1 if son in ns]
        pro = len(m.tabla.get(13, [])) // 2
        x += [(son, q, "FREEZE, REV 127", FREEZE, 127) for son, q in
              [(s, q) for s, q, c, _, _ in x if c == "plain" and (s == "RAIN PLUCK" or q == (13, pro))]]
        return x

    def lista(self):
        it = [x for x in self.t.bk_list()[1] if x["id"] == SETLIST]
        return bytes(self.t.bk_read(it[0])) if it else None

    def repone_efecto(self, a):
        """the set list as it was: only its PUNCH effect moves with these cases, and it is chosen again as a hand would, by CC;
        the object is never written, because writing it loads the stored song"""
        if a is None:
            return
        self.m.q.cc(CC_EFECTO, ((a[EFECTO] >> 2 & 31) * 128 + NFX - 1) // NFX)
        for _ in range(6):
            self.t.wait(2000)
            b = self.lista()
            if b == a:
                break
        d = [i for i in range(max(len(a), len(b or b""))) if a[i:i + 1] != (b or b"")[i:i + 1]]
        print("set list (object 40): %s" % ("as before" if not d else "DIFFERENT at bytes %s" % d), flush=True)

    def refreeze(self, modo, sonido, q, veces=10):
        """(QA FRZ-3) FREEZE let go and pressed again some 10 ms later, before its reverb is all halved"""
        t, cc = self.t, self.m.q.cc
        self.m.q.carga(*q)
        cc(CC_REV, 127)
        cc(CC_EFECTO, (FREEZE * 128 + NFX - 1) // NFX)
        t.wait(700)
        t.stats(clear=True)
        self.m.notas(OCHO, 100)
        t.wait(250)
        voces = 0
        for _ in range(veces):
            for v, ms in ((127, 300), (0, 10), (127, 300), (0, 250)):
                cc(CC_PUNCH, v)
                t.wait(ms)
            voces = max(voces, (t.stats() or {}).get("voices", 0))
        s = t.stats() or {}
        self.m.notas(OCHO, 0)
        t.wait(1500)
        print("%-8s %-12s FREEZE again after 10 ms, %d times: late %d, shed %d, given up %d, peak %.1f, voices %d" % (
            modo, sonido, veces, s.get("late", -1), s.get("shed", -1), s.get("given_up", -1),
            100 * s.get("audio_max_us", 0) / BLOQUE_US, voces), flush=True)

    def corre(self, modos, veces):
        lista = self.lista()
        antes = None if modos == ["NADA"] else self.lee()
        casos = self.sonidos()
        try:
            for v in range(veces):
                for modo in modos[v % len(modos):] + modos[:v % len(modos)]:
                    if antes:
                        self.m.play(False)                 # (not written while the song plays)
                        self.pone(modo)
                    self.m.play(True)
                    self.t.wait(1500)
                    self.t.stats(clear=True)
                    self.m.toca(modo, "drums alone", 1, "-", n=0)
                    if self.m.filas[-1]["c1_busy"] < 10 and self.salida and not isinstance(self.t, EmuTarget):
                        raise TargetError("the drums do not sound: core 2 at %.1f" % self.m.filas[-1]["c1_busy"])
                    for son, q, caso, fx, rev in casos:
                        self.m.q.carga(*q)
                        if rev is not None:
                            self.m.q.cc(CC_REV, rev)
                        self.t.wait(700)
                        self.m.toca(modo, caso, 1, son, fx)
                        if caso.startswith("FREEZE"):
                            self.refreeze(modo, son, q)
        finally:
            if (self.t.stats() or {}).get("playing"):
                self.m.play(False)
            if antes:
                self.pone(antes)
            self.repone_efecto(lista)
            self.m.cierra()                                # (it closes the port)
        print("\n%-8s %-16s %-16s  shed  given up  late  peak   voices  held back  core 2 wait" % ("mode", "sound", "case"))
        for k in dict.fromkeys((f["grupo"], f["sonido"], f["caso"]) for f in self.m.filas):
            f = [x for x in self.m.filas if (x["grupo"], x["sonido"], x["caso"]) == k]
            n = 0 if k[1] == "-" else 8
            print("%-8s %-16s %-16s  %4d  %8d  %4d  %5.1f  %6d  %9d  %.1f" % (
                *k, sum(x["shed"] for x in f), sum(x["given_up"] for x in f), sum(x["late"] for x in f), max(x["pico"] for x in f),
                max(x["voces"] for x in f), max(0, n - max(x["voces"] for x in f)), max(x["c1_wait"] for x in f)))
        for modo in modos:
            f = [x for x in self.m.filas if x["grupo"] == modo]
            print("%s: shed %d, given up %d, late %d, peak %.1f" % (modo, sum(x["shed"] for x in f), sum(x["given_up"] for x in f),
                                                                   sum(x["late"] for x in f), max(x["pico"] for x in f)))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--veces", type=int, default=2)
    a.add_argument("--salida", default="modos-27")
    a.add_argument("--lee", action="store_true")
    a.add_argument("--pone", choices=list(MODOS))
    a.add_argument("--casos")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("it sounds and changes the live sound: --jim-dijo-si is missing")
    casos = o.casos.split(",") if o.casos else []
    if casos != ["NADA"] and [c for c in casos if c not in MODOS]:
        raise SystemExit("--casos: %s, or NADA alone" % ", ".join(MODOS))
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    s = t.stats()
    if not s or s.get("playing") or s.get("show"):
        raise SystemExit("no answer, playing or in SHOW")
    x = Modos(t, o.canal, o.salida)
    if casos:
        x.corre(casos, o.veces)
        return
    if o.pone:
        x.pone(o.pone)
    else:
        print("NOTES: %s" % x.lee())
    t.close()


if __name__ == "__main__":
    main()
