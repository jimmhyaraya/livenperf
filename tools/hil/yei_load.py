#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF Yei Edition: how many notes each synth holds on the keyboard's processor (one core, or two).

Needs Yei 0.7.6 or later on the keyboard (the editor's commands 90 YEI_LOAD and 93 YEI_LOADSTAT, web/EDITOR_PROTOCOL.md)
and, on the computer, mido and python-rtmidi (tools/hil/requirements.txt). It only loads sounds and plays notes over
USB-MIDI: nothing is saved, nothing is installed, the keyboard's memory is not written.

  python3 yei/tools/yei_load.py --list                     the MIDI ports
  python3 yei/tools/yei_load.py --quick  -o yei-load.csv   ~20 min: 3 sounds a synth, 1 .. 8 notes, once
  python3 yei/tools/yei_load.py          -o yei-load.csv   ~65 min: every sound with 8 notes, then the two that cost
                                                           the most of each synth with 1 .. 8 notes, twice
  python3 yei/tools/yei_load.py --synth J-PRO              one synth alone (~8 min)
  options: --port NAME (default: the first port with "Felucca" or "LIVEnPERF" in its name), --synth J-PRO (one synth),
           --hold 3.0 (seconds a chord sounds), --reps 2
           --c1v 0,auto,4 (a two-core build: every case once with each setting: the voices the second core takes of a
           part, 0 none .. 8, auto its own share; auto+fx: its reverb and delay on the second core too; so many times as
           long. At the end it is left on auto)

           --set 61=8,66=2 (parameters of the sound's, after each load: editor.c ED_SET), --gset 25=7 (global ones, put back at the end),
           --only 640 (one preset),
           --sends 100 (REV LEVEL and DLY LEVEL of every sound at this, by CC91 and CC94, nothing saved: with both at
           work. Without it each sound has its own, and most have none: the effects rest, and cost nothing)

A case: the sound is loaded, the counters are set to zero, the notes go down together (velocity 110), sound for --hold
seconds and go up; then the counters are read. Per case the CSV has: the load the screen's MENU shows (cpu, %), the
longest audio buffer as a share of the time it has (peak, %: 100 is the limit), the buffers that came late (late: each
can be heard as a click), the notes the keyboard let go to keep up (shed, given_up). A sound "holds n notes" when the
case with n notes has late = 0, shed = 0 and given_up = 0 in every repetition.
A two-core build also answers for its second core: c1_on (1: it answers), c1_why (why not: 0, 1 it read a wrong job, 2 one
was late, 3 not started again until power-off), c1_peak_us (its longest block), c1_wait_us (the first core's longest wait
for it), c1_blocks (blocks shared since the counters' zero, the low 14 bits: 16384 blocks are 11.9 s), c1_lost (times its
voices were given up since power-on). c1v: the setting asked for (empty: none asked). With one core they are empty.
no_reply: requests the keyboard did not answer within 2 s in this case and were sent again (up to twice; then it stops).
Any above 0 is worth a look: a message lost, or a keyboard too busy to answer.

Do not touch the keyboard while it runs: a knob or a pad changes the sound being measured.
"""
import argparse
import csv
import os
import sys
import time

HDR = [0x7D, 0x46, 0x4C]
SET = 3
PING, YEI_INFO, YEI_LOAD, YEI_NOW, YEI_LOADSTAT = 25, 82, 90, 92, 93
# yei_panel.h YEI_G*: the first preset number of each synth (64 a group; J-106 has four groups)
SYNTHS = [("J-106", 0, 256), ("J-MINI", 256, 64), ("J-PRO", 320, 64), ("J-FISA", 384, 64), ("J-C80", 448, 64),
          ("J-CZ1", 576, 64), ("J-B3", 640, 64), ("J-BEAT", 704, 64), ("J-8", 832, 64), ("J-OBX", 896, 64),
          ("J-DX7", 960, 64)]
CHORD = [48, 55, 60, 64, 67, 72, 76, 79]            # the notes of a case, in this order (C3 G3 C4 E4 G4 C5 E5 G5)
C1 = ["c1_on", "c1_why", "c1_peak_us", "c1_wait_us", "c1_blocks", "c1_lost"]    # (a two-core build's)
PK = ["pk_voices", "pk_let_go", "pk_fading", "pk_bits"]  # what the longest buffer held; bits: 1 a flash write, 2 a sound change, 4 a new voice
FIELDS = ["synth", "preset", "notes", "rep", "cpu", "peak", "peak_us", "late", "shed", "given_up", "c1v"] + C1 + PK + ["no_reply"]
C1V_AUTO = 127                                      # the second core's own share (YEI_LOADSTAT's second byte)


def c1v_list(text):
    """--c1v's list -> [(its name in the CSV, the request's two bytes: the voices, the effects)]"""
    out = []
    for w in text.split(","):
        w = w.strip().lower()
        n, fx = (w[:-3], 1) if w.endswith("+fx") else (w, 0)
        if n == "auto":
            out.append((w, (C1V_AUTO, fx)))
        elif n in list("012345678") and n:
            out.append((w, (int(n), fx)))
        else:
            raise argparse.ArgumentTypeError("%r: 0 .. 8 or auto, +fx after it for the effects there too, with commas between" % w)
    return out


class Unit:
    def __init__(self, name):
        import mido
        self.mido = mido
        ins, outs = mido.get_input_names(), mido.get_output_names()

        def pick(names):
            for n in names:
                if name and name.lower() in n.lower():
                    return n
            for n in names:
                if not name and ("felucca" in n.lower() or "livenperf" in n.lower()):
                    return n
            sys.exit("no MIDI port for the keyboard (see --list, give --port)")
        self.i = mido.open_input(pick(ins))
        self.o = mido.open_output(pick(outs))
        self.lost = 0                                # requests without a reply, since case() last looked

    def ask(self, cmd, args=(), wait=2.0, tries=3):
        """one request, its reply's bytes after the command; without one, sent again (None: no reply at all). Every
        request here may be sent twice: a sound loaded again, counters read or set to zero again"""
        for k in range(tries):
            r = self.ask1(cmd, args, wait)
            if r is not None:
                return r
            self.lost += 1
            print("%s no reply to command %d %s (%d)" % (time.strftime("%H:%M:%S"), cmd, list(args), k + 1), file=sys.stderr, flush=True)
        return None

    def ask1(self, cmd, args, wait):
        for _ in self.i.iter_pending():
            pass
        self.o.send(self.mido.Message("sysex", data=HDR + [cmd] + list(args)))
        end = time.time() + wait
        while time.time() < end:
            m = self.i.poll()
            if m is None:
                time.sleep(0.002)
            elif m.type == "sysex" and list(m.data[:3]) == HDR and len(m.data) > 3 and m.data[3] == cmd:
                return list(m.data[4:])
        return None

    def load(self, p):
        r = self.ask(YEI_LOAD, [p & 127, p >> 7])
        return r is not None and len(r) >= 3 and r[2] == 0

    def stat(self, reset, c1v=None):
        """the counters (reset: then from zero); c1v: the voices the second core takes from now on (a two-core build)"""
        r = self.ask(YEI_LOADSTAT, [1 if reset else 0] + list(c1v or []))
        if r is None or len(r) < 12 or r[0] != 1:
            sys.exit("the keyboard does not answer command 93: it needs Yei Edition 0.7.6 or later")
        v = [r[2 + 2 * k] | r[3 + 2 * k] << 7 for k in range(5)]
        s = {"cpu": r[1], "peak_us": v[0], "peak": round(100.0 * v[0] / max(v[1], 1), 1), "late": v[2],
             "shed": v[3], "given_up": v[4]}
        if len(r) >= 22:                             # (two cores: two flags, then four numbers more)
            s.update(zip(C1, [r[12], r[13]] + [r[14 + 2 * k] | r[15 + 2 * k] << 7 for k in range(4)]))
        if len(r) >= 26:
            s.update(zip(PK, r[22:26]))
        return s

    def notes(self, n, on):
        for k in CHORD[:n]:
            self.o.send(self.mido.Message("note_on" if on else "note_off", note=k, velocity=110 if on else 0))


SENDS = None                                         # --sends: CC91 (REV) and CC94 (DLY) of every sound measured
SETS = []                                            # --set, --gset: (0 the sound's, 1 global; its number; its value)


def pairs(text):
    """--set's list, 61=8,62=8 -> [(61, 8), (62, 8)]"""
    try:
        return [(int(p), int(v)) for p, v in (x.split("=") for x in text.split(","))]
    except ValueError:
        raise argparse.ArgumentTypeError("P=V,P=V: whole numbers")


def put(u, kind, p, v):
    """one value (editor.c ED_SET); what the keyboard then has, None: no reply"""
    x = (v + 8192) & 0x3FFF
    r = u.ask(SET, [kind, p, x & 127, x >> 7])
    return None if r is None or len(r) < 4 else (r[2] | r[3] << 7) - 8192


def case(u, w, synth, p, n, rep, hold, c1v=None):
    u.lost = 0
    if not u.load(p):
        return None
    if SENDS is not None:                            # (the sound's own values again with the next load)
        for cc in (91, 94):
            u.o.send(u.mido.Message("control_change", control=cc, value=SENDS))
    for kind, p2, v in SETS:                         # (.. these too, but the global ones: put back at the end)
        got = put(u, kind, p2, v)
        if got != v:
            sys.exit("%s %d = %d: the keyboard has %s" % ("global" if kind else "parameter", p2, v, got))
    time.sleep(0.8)                                  # (the sound's load, its voice, the screen; and past yei_last.c's
                                                     # record of it 0.4 s after, 2-3 ms with the interrupts off: a late
                                                     # buffer that is not the sound's)
    u.stat(True, c1v and c1v[1])
    u.notes(n, True)
    time.sleep(hold)
    s = u.stat(False)
    u.notes(n, False)
    time.sleep(1.2)                                  # (the release, before the next sound)
    row = dict(synth=synth, preset=p, notes=n, rep=rep, c1v=c1v[0] if c1v else "", no_reply=u.lost, **s)
    w.writerow(row)
    return row


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--port", default="")
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--synth", default="")
    ap.add_argument("--hold", type=float, default=3.0)
    ap.add_argument("--reps", type=int, default=2)
    ap.add_argument("--c1v", type=c1v_list, default=None, metavar="0,auto,4")
    ap.add_argument("--sends", type=int, choices=range(128), default=None, metavar="0..127")
    ap.add_argument("--set", type=pairs, default=[], metavar="P=V,..", help="values of the sound's, after each load")
    ap.add_argument("--gset", type=pairs, default=[], metavar="G=V,..", help="global values (the echo's), after each load")
    ap.add_argument("--only", type=int, default=None, metavar="PRESET", help="this preset number alone, 1 to 8 notes")
    ap.add_argument("--chord", default=None, metavar="48,52,..", help="eight notes in place of the usual ones (J-8's SPLIT: four a side)")
    ap.add_argument("-o", "--out", default="yei-load.csv")
    a = ap.parse_args()
    if a.chord:
        CHORD[:] = [int(x) for x in a.chord.split(",")]
        if len(CHORD) != 8 or not all(0 <= x < 128 for x in CHORD):
            sys.exit("--chord: eight notes, 0 .. 127")
    global SENDS, SETS
    SENDS = a.sends
    SETS = [(0, p, v) for p, v in a.set] + [(1, p, v) for p, v in a.gset]
    if a.list:
        import mido
        print("in: ", mido.get_input_names())
        print("out:", mido.get_output_names())
        return
    u = Unit(a.port)
    if u.ask(PING) is None:
        sys.exit("the keyboard does not answer (is it the Yei Edition, by USB, with no editor page open?)")
    if a.c1v and "c1_on" not in u.stat(False):
        sys.exit("--c1v: this Yei Edition is a one-core build")
    sets = a.c1v or [None]
    now = u.ask(YEI_NOW)
    back = (now[0] | now[1] << 7) if now and len(now) >= 2 else 16383
    was = []                                         # (the global values as they were)
    for p, _ in a.gset:
        r = u.ask(2, [1, p])                         # (ED_GET)
        if r and len(r) >= 4:
            was.append((p, (r[2] | r[3] << 7) - 8192))
    f = open(a.out, "w", newline="")
    w = csv.DictWriter(f, fieldnames=FIELDS)
    w.writeheader()
    summary = []
    try:
        for name, first, span in SYNTHS:
            if a.synth and a.synth.upper() != name:
                continue
            have = [p for p in range(first, first + span) if u.load(p)]   # (the presets this synth has)
            if a.only is not None:
                have = [p for p in have if p == a.only]
            if not have:
                continue
            if a.quick:
                pick = [have[0], have[len(have) // 2], have[-1]]
                a.reps = 1
            else:                                    # every sound with the whole chord, the two dearest picked
                cost = []
                for p in have:
                    rs = [case(u, w, name, p, 8, 0, min(a.hold, 2.0), c) for c in sets]
                    rs = [(r["shed"] + r["given_up"] + r["late"], r["peak"], p) for r in rs if r]
                    if rs:                           # (the dearest with any of the settings)
                        cost.append(max(rs))
                    f.flush()
                pick = [p for _, _, p in sorted(cost, reverse=True)[:2]]
            for p in pick:
                holds = [0] * len(sets)
                for n in range(1, 9):
                    ok = [True] * len(sets)
                    for rep in range(1, a.reps + 1):
                        for k, c in enumerate(sets):
                            r = case(u, w, name, p, n, rep, a.hold, c)
                            ok[k] = ok[k] and r is not None and not (r["late"] or r["shed"] or r["given_up"])
                    f.flush()
                    holds = [n if o and h == n - 1 else h for o, h in zip(ok, holds)]
                for c, h in zip(sets, holds):
                    tag = name + (" c1v " + c[0] if c else "")
                    summary.append((tag, p, h))
                    print("%-7s preset %4d: holds %d notes" % (tag, p, h), flush=True)
    finally:
        u.notes(8, False)
        if a.c1v:
            u.ask(YEI_LOADSTAT, [0, C1V_AUTO, 1])    # (as it starts since 0.8.7: its own share, the effects there too)
        for p, v in was:
            put(u, 1, p, v)
        if back != 16383:
            u.load(back)                             # (the sound it was playing)
        f.close()
    print("\nwritten:", a.out)
    for name in dict.fromkeys(s[0] for s in summary):
        print("%-7s holds %d notes with its dearest sound measured" % (name, min(h for s, _, h in summary if s == name)))


if __name__ == "__main__":
    main()
    sys.stdout.flush()
    os._exit(0)                                          # (rtmidi's close may hang on the Mac at the exit)
