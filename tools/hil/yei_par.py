#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""Yei Edition 0.9.8 and later: the load of J-8's DUAL and SPLIT and J-OBX's DOUBLE and SPLIT, two layers at once.

A pair starts by its pad, or with a sound that has one stored: writing its parameter (yei_load.py --set 83=1) does NOT start
it. So this stores the sound with its pair in an empty USER place, loads it from there, looks at track 2 (it must sound),
measures, and empties the place again. It writes the USER sounds' flash, nothing else.

  yei_par.py --jim-dijo-si --presets 896,897 --modos 0,1,2 [--sends 64] [--reps 3] [--hold 2] -o par.csv
  modes: 0 WHOLE (the same sound from the same place, to compare), 1 DUAL / DOUBLE, 2 SPLIT. LOWER is the same preset.
Eight notes, four on each side of the split point (60), so both layers play in SPLIT."""
import argparse
import csv
import os
import sys
import time

import yei_load as Y

TRACK, UP_LIST, UP_STORE, UP_ERASE, USER = 27, 16, 19, 21, 512
KEYM, LOWL, LOWH, SPLT, BAL = 83, 84, 85, 86, 87         # core.h P_LN0 .. (eng_ju8.c J8_KEYM ..)
NOTAS = (48, 52, 55, 59, 60, 64, 67, 71)
CAMPOS = ["preset", "mode", "rep", "track2"] + [c for c in Y.FIELDS if c not in ("synth", "preset", "notes", "rep", "c1v", "no_reply")]


def libre(u):
    for s in (0, 16):
        r = u.ask(UP_LIST, [s, 16])
        if r is None:
            sys.exit("UP_LIST: no answer")
        i = 3
        for k in range(r[1]):
            if not r[i]:
                return s + k
            i += 2
            while r[i]:
                i += 1
            i += 1
    sys.exit("no USER place is empty")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true", required=True)
    a.add_argument("--port", default="")
    a.add_argument("--presets", required=True)
    a.add_argument("--modos", default="0,1,2")
    a.add_argument("--sends", type=int, default=None)
    a.add_argument("--reps", type=int, default=3)
    a.add_argument("--hold", type=float, default=2.0)
    a.add_argument("-o", "--out", default="yei-par.csv")
    o = a.parse_args()
    u = Y.Unit(o.port)
    lugar, f = libre(u), open(o.out, "w", newline="")
    w = csv.DictWriter(f, fieldnames=CAMPOS, extrasaction="ignore")
    w.writeheader()
    print("USER place %d" % (lugar + 1))

    def toca(on):
        for n in NOTAS:
            u.o.send(u.mido.Message("note_on" if on else "note_off", note=n, velocity=110 if on else 0))

    try:
        for p in (int(x) for x in o.presets.split(",")):
            for m in (int(x) for x in o.modos.split(",")):
                if not u.load(p):
                    print("preset %d: not here" % p)
                    break
                time.sleep(0.8)
                for k, v in ((KEYM, m or 127), (LOWL, p & 127), (LOWH, p >> 7), (SPLT, 60), (BAL, 64)):
                    if Y.put(u, 0, k, v) != v:
                        sys.exit("parameter %d: %d not taken" % (k, v))
                r = u.ask(UP_STORE, [lugar] + list(b"PAIR TEST"), wait=5.0, tries=1)
                if not r or r[1]:
                    sys.exit("UP_STORE: %s" % r)
                for v in range(o.reps):
                    u.load(0)                            # (another synth's: the pair of before ends)
                    time.sleep(0.5)
                    if not u.load(USER + lugar):
                        sys.exit("the USER sound does not load")
                    for cc in (91, 94) if o.sends is not None else ():
                        u.o.send(u.mido.Message("control_change", control=cc, value=o.sends))
                    time.sleep(1.0)
                    t = u.ask(TRACK)                     # (selected, tracks, then 6 bytes each: engine, preset, level, mute, armed)
                    suena = t[2 + 6 + 4] == 0
                    if suena != bool(m):
                        sys.exit("mode %d: track 2 is %s: the pair did not %s" % (m, "on" if suena else "muted", "start" if m else "end"))
                    u.stat(True)
                    toca(True)
                    time.sleep(o.hold)
                    s = u.stat(False)
                    toca(False)
                    time.sleep(1.2)
                    w.writerow({"preset": p, "mode": m, "rep": v + 1, "track2": int(suena), **s})
                    f.flush()
                    print("%d %-6s %d  peak %.1f  late %d  shed %d  given_up %d  %s" % (
                        p, ("WHOLE", "DUAL", "SPLIT")[m], v + 1, s["peak"], s["late"], s["shed"], s["given_up"],
                        " ".join("%s %s" % (k, s.get(k)) for k in Y.PK)), flush=True)
    finally:
        toca(False)
        u.load(0)
        time.sleep(0.5)
        r = u.ask(UP_ERASE, [lugar], wait=5.0, tries=1)
        print("USER place %d emptied: %s" % (lugar + 1, "yes" if r and not r[1] else r))
        f.close()
        sys.stdout.flush()
        os._exit(0)                                      # (rtmidi's close may hang on the Mac, and nothing is left to do)


if __name__ == "__main__":
    main()
