#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""What each function of LIVEnPERF costs the audio: the same held notes with the function off and on, in turns.

  cargas.py --jim-dijo-si [--port X] [--veces 4] [--salida cargas]     about 14 minutes
  cargas.py --jim-dijo-si --primero                             only the USB audio, the screen and all together, 4 minutes
  cargas.py --emulador livenperf.wasm --veces 1                        tries the script (the emulator measures no load)

It SOUNDS and changes the live sound; it stores nothing but GLO's CLICK, put back at the end. Load: % of a block's time,
the mean of a window; peak: its longest block. loop: the main loop's longest turn, ms (screen, lights, MIDI in).
The cases "8 notes struck" have the drums playing and the chord struck every 700 ms, the attack counted: the ones that
can shed notes. The peak leaves out what the 10 kHz interrupt takes (keys, lights, USB audio); late and shed see it."""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lnp_proto as P  # noqa: E402
from cpu_motores import BLOQUE_US, CC_EFECTO, CC_PUNCH, NFX, v14  # noqa: E402
from medicion_26 import OCHO, TRACK_PARAM, Medidor, nucleo1  # noqa: E402
from targets import FS, PORT_RE, EmuTarget, FM1Target, TargetError  # noqa: E402

AMODE, ARATE, GLO = 17, 18, 98                             # (core.h P_AMODE P_ARATE; lnp_bk.c LNP_BK_GLO: CLICK first)
ACORDE = [48, 55, 60, 64]
EFECTOS = {"LOOP 8": 1, "STUTTER": 4, "GATE": 13, "KILL MID": 17, "REWIND": 19, "AUTO-PAN": 22, "FADE OUT": 26}
TICKS = 24e6 * 32 / 44100                                  # (cpu1_ticks: 24 a us)
CC_LIBRE = 85                                              # (no function in the factory map)


def prof(s):
    """a measuring build's counters: each function's share of the time and its longest, in % of a 32-sample block"""
    p = s.get("prof")
    if not p or not p["block"][2]:
        return {}
    todo = p["block"][2] * TICKS                           # (the time the blocks counted last)
    return {k + c: round(100 * v / d, 2) for k, (sum_, top, _) in p.items() for c, v, d in (("", sum_, todo), ("_max", top, TICKS))}


class Cargas:
    def __init__(self, t, canal, veces):
        self.t, self.m, self.veces, self.filas = t, Medidor(t, canal, "cargas"), veces, []
        self.st, self.rec = self.m.q.ch, None

    def param(self, k, v):
        b = self.m.q.pide(TRACK_PARAM, bytes([0, k]) + v14(v))
        if b is None or bytes(b[:4]) != bytes([0, k]) + v14(v):
            raise TargetError("parameter %d not taken" % k)

    def usb(self, on):
        """the computer records the keyboard's USB audio (nothing is kept)"""
        if self.rec:
            self.rec.stop()
            self.rec.close()
            self.rec = None
        if on and not isinstance(self.t, EmuTarget):
            import sounddevice as sd
            dev = [k for k, d in enumerate(sd.query_devices()) if d["max_input_channels"] >= 2 and PORT_RE.search(d["name"])]
            if not dev:
                raise TargetError("no USB audio input")
            self.rec = sd.InputStream(device=dev[0], channels=2, dtype="int16", samplerate=FS, callback=lambda *a: None)
            self.rec.start()
            self.t.wait(300)

    def todo(self, on):
        """USB audio, CLICK and a page being drawn, over the drums that already play"""
        self.click(on)
        self.m.pantalla("EDIT" if on else "STAGE")
        self.usb(on)

    def golpes(self, que, caso, on, ms=4200, son="REED KEYS"):
        """the attack counted: the chord struck again and again"""
        self.m.q.carga(*(self.m.busca(son or "REED KEYS", 14) or (14, 0)))  # (of the heaviest with 8 notes)
        self.param(AMODE, 1 if que == "arp" and on else 0)
        self.t.wait(1700)                                  # (a button's notice on the screen lasts 1.5 s)
        self.t.stats(clear=True)
        x = []
        for k in range(ms // 700):
            if son:                                        # (None: nothing struck)
                self.m.notas(OCHO, 100)
            for _ in range(5):
                self.t.wait(100)
                x.append(self.lee())
            self.m.notas(OCHO, 0)
            self.t.wait(200)
        self.apunta(que, caso, on, x, 0)

    def lee(self):
        s = self.t.stats()
        if s is None:
            raise TargetError("STATS does not answer")
        return s

    def apunta(self, que, caso, on, x, midi):
        s, n = x[-1], len(x)
        self.filas.append({"que": que, "caso": caso, "on": int(on), "carga": round(sum(v["cpu_pct"] for v in x) / n, 2),
                           "pico": round(100 * s.get("audio_max_us", 0) / BLOQUE_US, 1),
                           "c1": round(sum(nucleo1(v)["c1_busy"] for v in x) / n, 2),
                           "voces": round(sum(v.get("voices", 0) for v in x) / n, 1), "loop": s.get("loop_max_ms", 0),
                           "late": s.get("late", 0), "shed": s.get("shed", 0), "midi": midi, **prof(s)})

    def ventana(self, que, caso, on, notas, medio=None, ms=3000):
        """notes down, 600 ms for the attack, the counters cleared, the window"""
        self.m.q.carga(14, 0)
        self.param(AMODE, 1 if que == "arp" and on else 0)
        self.t.wait(700)
        self.m.notas(notas, 100)
        self.t.wait(600)
        self.t.stats(clear=True)
        x, i = [], 0
        for _ in range(ms // 100):
            if medio:
                for _ in range(10):                        # (10 messages every 10 ms: about 1000 a second)
                    for _ in range(10):
                        medio(i)
                        i += 1
                    self.t.wait(10)
            else:
                self.t.wait(100)
            x.append(self.lee())
        self.m.notas(notas, 0)
        self.apunta(que, caso, on, x, i)

    def par(self, que, caso, notas, pone=None, medio=None):
        """off and on, in turns, the order turned round each time"""
        for v in range(self.veces):
            for on in (False, True) if v % 2 == 0 else (True, False):
                if pone:
                    pone(on)
                if notas:
                    self.ventana(que, caso, on, notas, medio if on else None)
                else:
                    self.golpes(que, caso, on)
                if pone and que in ("punch", "usb", "all"):
                    pone(False)
        a, b = ([f for f in self.filas if (f["que"], f["caso"], f["on"]) == (que, caso, k)] for k in (0, 1))
        med = lambda w, k: sum(f[k] for f in w) / len(w)  # noqa: E731
        ruido = max(f["carga"] for f in a) - min(f["carga"] for f in a)
        print("%-8s %-22s load %5.1f -> %5.1f (%+.1f, off varies %.1f)  peak %5.1f -> %5.1f  core 2 %4.1f -> %4.1f  voices %.1f -> %.1f"
              "  loop %d -> %d ms  late %d -> %d  shed %d -> %d" % (
                  que, caso, med(a, "carga"), med(b, "carga"), med(b, "carga") - med(a, "carga"), ruido, max(f["pico"] for f in a),
                  max(f["pico"] for f in b), med(a, "c1"), med(b, "c1"), med(a, "voces"), med(b, "voces"), max(f["loop"] for f in a),
                  max(f["loop"] for f in b), *(sum(f[k] for f in w) for k in ("late", "shed") for w in (a, b))), flush=True)
        for k in P.PROF if "block" in a[0] else ():
            x, y = med(a, k), med(b, k)
            if que == "nothing" or abs(y - x) >= 0.1:
                print("      %-8s %6.2f -> %6.2f %% (%+.2f)  longest %6.1f -> %6.1f" % (
                    k, x, y, y - x, max(f[k + "_max"] for f in a), max(f[k + "_max"] for f in b)), flush=True)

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

    def corre(self, primero):
        t = self.t
        self.glo = self.m.objeto(GLO)
        try:
            self.m.play(True)
            self.par("nothing", "8 notes struck", None)
            self.par("usb", "8 notes struck", None, self.usb)
            self.par("arp", "8 notes struck", None)
            self.par("screen", "8 notes struck", None, lambda on: self.m.pantalla("EDIT" if on else "STAGE"))
            self.par("all", "8 notes struck", None, self.todo)
            self.m.pantalla("STAGE")
            self.m.play(False)
            if primero:
                return
            self.par("nothing", "the same, twice", ACORDE)  # (what two equal windows differ in: under this, nothing is known)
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
            self.usb(False)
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
    a.add_argument("--primero", action="store_true")
    a.add_argument("--salida", default="cargas")
    o = a.parse_args()
    if not (o.emulador or o.jim_dijo_si):
        a.error("--emulador FILE or --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    print("INFO", t.info()["text"])
    c = Cargas(t, o.canal, o.veces)
    try:
        c.corre(o.primero)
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
