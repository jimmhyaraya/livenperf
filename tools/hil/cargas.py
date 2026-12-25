#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""What each function of LIVEnPERF costs the audio: the same held notes with the function off and on, in turns.

  cargas.py --jim-dijo-si [--port X] [--veces 4] [--salida cargas]     about 9 minutes
  cargas.py --emulador livenperf.wasm --veces 1                        tries the script (the emulator measures no load)

It SOUNDS and changes the live sound; it stores nothing but GLO's CLICK, put back at the end. Load: % of a block's time,
the mean of a window; peak: its longest block. loop: the main loop's longest turn, ms (screen, lights, MIDI in).
NOT seen by these counters: the interrupt that reads the keys and drives the lights (the audio's time leaves it out), and
the main loop's own load."""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cpu_motores import BLOQUE_US, CC_EFECTO, CC_PUNCH, NFX, v14  # noqa: E402
from medicion_26 import TRACK_PARAM, Medidor, nucleo1  # noqa: E402
from targets import EmuTarget, FM1Target, TargetError  # noqa: E402

AMODE, ARATE, GLO = 17, 18, 98                             # (core.h P_AMODE P_ARATE; lnp_bk.c LNP_BK_GLO: CLICK first)
ACORDE = [48, 55, 60, 64]
EFECTOS = {"LOOP 8": 1, "STUTTER": 4, "GATE": 13, "KILL MID": 17, "REWIND": 19, "AUTO-PAN": 22, "FADE OUT": 26}
CC_LIBRE = 85                                              # (no function in the factory map)


class Cargas:
    def __init__(self, t, canal, veces):
        self.t, self.m, self.veces, self.filas = t, Medidor(t, canal, "cargas"), veces, []
        self.st = self.m.q.ch

    def param(self, k, v):
        b = self.m.q.pide(TRACK_PARAM, bytes([0, k]) + v14(v))
        if b is None or bytes(b[:4]) != bytes([0, k]) + v14(v):
            raise TargetError("parameter %d not taken" % k)

    def ventana(self, que, caso, on, notas, medio=None, ms=3000):
        """notes down, 600 ms for the attack, the counters cleared, the window"""
        self.m.q.carga(14, 0)
        self.param(AMODE, 1 if que == "arp" and on else 0)
        self.t.wait(700)
        self.m.notas(notas, 100)
        self.t.wait(600)
        self.t.stats(clear=True)
        cpu, c1, voces, i = [], [], [], 0
        for _ in range(ms // 100):
            if medio:
                for _ in range(10):                        # (10 messages every 10 ms: about 1000 a second)
                    for _ in range(10):
                        medio(i)
                        i += 1
                    self.t.wait(10)
            else:
                self.t.wait(100)
            s = self.t.stats()
            if s is None:
                raise TargetError("STATS does not answer")
            cpu.append(s["cpu_pct"])
            voces.append(s.get("voices", 0))
            c1.append(nucleo1(s)["c1_busy"])
        self.m.notas(notas, 0)
        self.filas.append({"que": que, "caso": caso, "on": int(on), "carga": round(sum(cpu) / len(cpu), 2),
                           "pico": round(100 * s.get("audio_max_us", 0) / BLOQUE_US, 1), "c1": round(sum(c1) / len(c1), 2),
                           "voces": round(sum(voces) / len(voces), 1), "loop": s.get("loop_max_ms", 0),
                           "late": s.get("late", 0), "shed": s.get("shed", 0), "midi": i})

    def par(self, que, caso, notas, pone=None, medio=None):
        """off and on, in turns, the order turned round each time"""
        for v in range(self.veces):
            for on in (False, True) if v % 2 == 0 else (True, False):
                if pone:
                    pone(on)
                self.ventana(que, caso, on, notas, medio if on else None)
                if pone and que == "punch":
                    pone(False)
        a, b = ([f for f in self.filas if (f["que"], f["caso"], f["on"]) == (que, caso, k)] for k in (0, 1))
        med = lambda w, k: sum(f[k] for f in w) / len(w)  # noqa: E731
        ruido = max(f["carga"] for f in a) - min(f["carga"] for f in a)
        print("%-8s %-22s load %5.1f -> %5.1f (%+.1f, off varies %.1f)  peak %5.1f -> %5.1f  core 2 %4.1f -> %4.1f  voices %.1f -> %.1f"
              "  loop %d -> %d ms  late %d -> %d  shed %d -> %d" % (
                  que, caso, med(a, "carga"), med(b, "carga"), med(b, "carga") - med(a, "carga"), ruido, max(f["pico"] for f in a),
                  max(f["pico"] for f in b), med(a, "c1"), med(b, "c1"), med(a, "voces"), med(b, "voces"), max(f["loop"] for f in a),
                  max(f["loop"] for f in b), *(sum(f[k] for f in w) for k in ("late", "shed") for w in (a, b))), flush=True)

    def click(self, on):
        d = bytearray(self.glo)
        d[4], d[5] = (2 if on else 0), 0
        self.m.play(False)
        rc = self.t.bk_write(GLO, bytes(d))
        if rc:
            raise TargetError("CLICK: rc %d" % rc)
        self.t.wait(1500)
        self.m.play(True)

    def punch(self, n):
        def pone(on):
            if on:
                self.m.q.cc(CC_EFECTO, (n * 128 + NFX - 1) // NFX)
            self.m.q.cc(CC_PUNCH, 127 if on else 0)
        return pone

    def corre(self):
        t = self.t
        self.glo = self.m.objeto(GLO)
        try:
            self.m.play(False)
            self.par("nada", "the same, twice", ACORDE)    # (what two equal windows differ in: under this, nothing is known)
            self.par("arp", "1 note held", [60])
            self.par("arp", "4 notes held", ACORDE)
            self.par("midi", "CC %d, no function" % CC_LIBRE, ACORDE, medio=lambda i: t.midi(0xB0 | self.st, CC_LIBRE, i & 127))
            self.par("midi", "pitch bend", ACORDE, medio=lambda i: t.midi(0xE0 | self.st, i * 8 & 127, 60 + (i >> 4 & 7)))
            t.midi(0xE0 | self.st, 0, 64)
            self.par("midi", "notes, another channel", ACORDE,
                     medio=lambda i: t.midi((0x80 if i & 1 else 0x90) | 14, 40 + (i >> 1) % 12, 0 if i & 1 else 80))
            for k, n in EFECTOS.items():
                self.par("punch", k, ACORDE, self.punch(n))
            self.par("pattern", "drums playing", ACORDE, self.m.play)
            self.par("click", "drums playing", ACORDE, self.click)
        finally:
            self.m.q.cc(CC_PUNCH, 0)
            self.m.play(False)
            if self.t.bk_write(GLO, bytes(self.glo)):
                print("GLO's CLICK was NOT put back")
            self.m.q.carga(14, 0)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--veces", type=int, default=4)
    a.add_argument("--salida", default="cargas")
    o = a.parse_args()
    if not (o.emulador or o.jim_dijo_si):
        a.error("--emulador FILE or --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    print("INFO", t.info()["text"])
    c = Cargas(t, o.canal, o.veces)
    try:
        c.corre()
        s = t.stats()
        print("crashes %s  c1_gave_up %s  boots %s" % tuple(s.get(k, "?") for k in ("crashes", "c1_gave_up", "boots")))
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
