#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""What a voice costs with and without the drums, with the second core ON and OFF: HARD STAB (J-106), --notas held notes at
full sustain, no PUNCH, nothing recorded. Only a measuring build with DRUMS counted for real (0d83bdbd).

  costo_voz.py --jim-dijo-si --salida costo-pro [--notas 4] [--vueltas 3] [--segundos 10]     about 6 minutes
  costo_voz.py --emulador livenperf.wasm --segundos 2 --vueltas 1                             tries the script

a: no drums, 2 cores; b: drums, 2 cores; c: drums, 1 core; d: no drums, 1 core. They go round a-b-c-d in each pass, each
pass starting at another one. A case that lets notes go stops everything: do it again with --notas 3. The chord's attack is
looked at apart: the notes it lost there are said (attack), and that case's cost a voice is not comparable.
  --escala: 1, 2 .. --notas notes in each case instead, a line each; the slope is what a voice costs
It SOUNDS, changes the live sound, and writes the settings (2ND CORE), which it puts back at the end and compares."""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cargas as C  # noqa: E402
from targets import EmuTarget, FM1Target, TargetError  # noqa: E402

CASOS = {"a": (0, 1), "b": (1, 1), "c": (1, 0), "d": (0, 0)}   # drums, second core
P_SUS = 3
MIRA = ("units0", "drums", "buses", "events", "tail", "wait", "block", "t5_in", "t5_half")


def corre(c, notas, vueltas, seg, emu):
    m, orden = c.m, list(CASOS)
    m.ajustes = m.objeto(1)
    m.smk = len(m.ajustes) == 104
    if len(m.ajustes) not in (88, 104):
        raise TargetError("settings of %d bytes: not this version's" % len(m.ajustes))
    son = m.busca("HARD STAB", 14)
    if not son:
        raise TargetError("no HARD STAB")
    for v in range(vueltas):
        for que in orden[v % 4:] + orden[:v % 4]:
            bateria, dos = CASOS[que]
            m.play(False)                                  # (the settings are not taken while the song plays)
            m.segundo(bool(dos))
            m.q.carga(*son)
            c.param(P_SUS, 127)
            m.play(bool(bateria))
            c.t.wait(1700)
            c.t.stats(clear=True)
            c.t.wait(2000)
            solo = c.lee()                                 # (the same, before the notes: what is not the voices)
            m.notas(C.OCHO[:notas], 100)
            c.t.wait(1500)
            s0 = c.lee()                                   # (what the attack cost: the counters since before the notes)
            c.t.stats(clear=True)
            x = []
            for _ in range(seg * 5):
                c.t.wait(200)
                x.append(c.lee())
            m.notas(C.OCHO[:notas], 0)
            c.apunta(que, "%d notes, pass %d" % (notas, v + 1), bateria, x, 0)
            f, s, p0 = c.filas[-1], x[-1], C.prof(solo)
            f.update(notas=notas, ataque_shed=s0.get("shed", 0), ataque_given_up=s0.get("given_up", 0), given_up=s.get("given_up", 0), voces_min=min(z.get("voices", 0) for z in x),
                     c1_wait=round(sum(z.get("c1_wait_q8", 0) for z in x) / len(x) / 2.56, 2),
                     c1_solo=round(solo.get("c1_busy_q8", 0) / 2.56, 1))
            f.update({k + "_solo": p0[k] for k in MIRA if k in p0})
            if "drums" not in f and not emu:
                raise TargetError("no counters: this is not the measuring build")
            if que == "b" and not emu and (f["c1_solo"] < 10 or not f["drums"]):
                raise TargetError("the drums do not sound: core 2 at %.1f, DRUMS %.2f" % (f["c1_solo"], f["drums"]))
            print("%s %s  voices %.1f (min %d)  peak %.1f  core 2 %.1f wait %.1f  shed %d  late %d  attack: shed %d given up %d | %s" % (
                que, f["caso"], f["voces"], f["voces_min"], f["pico"], f["c1"], f["c1_wait"], f["shed"], f["late"], f["ataque_shed"], f["ataque_given_up"],
                "  ".join("%s %.2f (%.2f)" % (k, f[k], f[k + "_solo"]) for k in MIRA if k in f)), flush=True)
            if f["shed"] or f["given_up"]:
                raise TargetError("notes let go with %d: do it again with one less" % notas)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--notas", type=int, default=4, choices=range(1, 9))
    a.add_argument("--escala", action="store_true")
    a.add_argument("--vueltas", type=int, default=3)
    a.add_argument("--segundos", type=int, default=10)
    a.add_argument("--salida", default="costo-voz")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("it sounds and changes the live sound: --jim-dijo-si is missing")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    s = t.stats()
    if not s or s.get("playing") or s.get("show"):
        raise SystemExit("no answer, playing or in SHOW")
    c = C.Cargas(t, o.canal, 1)
    try:
        for n in range(1, o.notas + 1) if o.escala else (o.notas,):
            corre(c, n, o.vueltas, o.segundos, bool(o.emulador))
    finally:
        filas = c.filas
        if filas:
            with open(o.salida + ".csv", "w", newline="", encoding="utf-8") as f:
                w = csv.DictWriter(f, list(filas[0]), extrasaction="ignore")
                w.writeheader()
                w.writerows(filas)
        c.m.cierra()                                       # (quiet, the settings back and compared)
    print("\nmean of the passes, % of the block; a voice = (units0 - units0_solo) / voices")
    for que, notas in [(q, n) for q in CASOS for n in sorted({f["notas"] for f in filas})]:
        v = [f for f in filas if f["que"] == que and f["notas"] == notas]
        if v and "units0" in v[0]:
            n = lambda k: sum(f[k] for f in v) / len(v)    # noqa: E731
            print("%s %d notes  voices %.1f  a voice %.3f  %s  core 2 %.1f  peak %.1f" % (
                que, notas, n("voces"), (n("units0") - n("units0_solo")) / max(n("voces"), 1), "  ".join("%s %.2f" % (k, n(k)) for k in MIRA), n("c1"), n("pico")))


if __name__ == "__main__":
    main()
