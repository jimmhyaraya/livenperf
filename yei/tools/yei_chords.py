#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF Yei Edition: chords in a row, by USB-MIDI alone (no serial port), the FM-1 as the SMK-37.

The passage of tools/hil/acordes_yei.py: ten 8-note chords, 0.8 s each and 0.2 s of silence, velocity 110, every second
one 2 semitones up, --reps times on each preset, with its own effects and with REV and DLY at --sends (CC91, CC94). The
counters are command 93's, set to zero before every repetition: here "peak" is that repetition's, not since power-on.

  python3 yei_chords.py -o acordes-fm1.csv                 J-PRO's Sweep Harm, Random Arp and Saw Arp, ~7 min
  python3 yei_chords.py --presets 374,0 --sends 100 --reps 3

It SOUNDS and changes the live sound; it stores nothing. The second core takes its own share and the effects (auto+fx,
as at power-on), and is left so. yei_load.py has to be in the same folder, and its needs are this one's. A keyboard that
restarts loses the USB port: the run stops with "no reply", and what was measured is in the CSV."""
import argparse
import csv
import sys
import time

import yei_load as yl

CHORDS = 10


def passage(u, on=0.8, off=0.2):
    for c in range(CHORDS):
        ns = [n + 2 * (c % 2) for n in yl.CHORD]
        for kind, wait in (("note_on", on), ("note_off", off)):
            for n in ns:
                u.o.send(u.mido.Message(kind, note=n, velocity=110 if kind == "note_on" else 0))
            time.sleep(wait)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--port", default="")
    a.add_argument("--presets", default="371,373,374", help="preset numbers (yei_load.py SYNTHS: the first of each synth)")
    a.add_argument("--sends", type=int, choices=range(128), default=64, metavar="0..127")
    a.add_argument("--reps", type=int, default=5)
    a.add_argument("-o", "--out", default="yei-chords.csv")
    o = a.parse_args()
    u = yl.Unit(o.port)
    if u.ask(yl.PING) is None:
        sys.exit("the keyboard does not answer (is it the Yei Edition, by USB, with no editor page open?)")
    two = [yl.C1V_AUTO, 1] if "c1_on" in u.stat(False) else None
    with open(o.out, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["preset", "effects", "rep", "cpu", "peak", "peak_us", "late", "shed", "given_up"]
                           + yl.C1 + ["no_reply"])
        w.writeheader()
        try:
            for p in (int(x) for x in o.presets.split(",")):
                for sends in (None, o.sends):
                    rows = []
                    for rep in range(1, o.reps + 1):
                        u.lost = 0
                        if not u.load(p):
                            print("preset %d: not in this version" % p)
                            break
                        if sends is not None:
                            for cc in (91, 94):
                                u.o.send(u.mido.Message("control_change", control=cc, value=sends))
                        time.sleep(1.5)                      # (past the load and the last preset's record in the flash)
                        u.stat(True, two)
                        passage(u)
                        s = u.stat(False)
                        rows.append(dict(preset=p, effects="own" if sends is None else sends, rep=rep, no_reply=u.lost, **s))
                        w.writerow(rows[-1])
                        f.flush()
                        time.sleep(1.3)
                    if rows:
                        print("preset %d effects %-3s: repetitions with late buffers %d of %d (late %d), shed %d, given up %d, "
                              "peak %.1f %%" % (p, rows[0]["effects"], sum(r["late"] > 0 for r in rows), len(rows),
                                                sum(r["late"] for r in rows), sum(r["shed"] for r in rows),
                                                sum(r["given_up"] for r in rows), max(r["peak"] for r in rows)), flush=True)
        finally:
            for n in yl.CHORD:
                for t in (0, 2):
                    u.o.send(u.mido.Message("note_off", note=n + t, velocity=0))


if __name__ == "__main__":
    main()
