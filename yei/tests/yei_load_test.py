#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
"""tools/yei_load.py with no keyboard: a fake mido whose port answers as firmware/src/editor_yei.c does (YEI_LOADSTAT, 93),
as a one-core build (12 bytes) and as a two-core one (22, with the second request byte). The CSV is checked.
  python3 yei/tests/yei_load_test.py"""
import csv
import os
import sys
import tempfile
import types

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import yei_load as yl

HDR = [0x7D, 0x46, 0x4C]


def b14(v):
    return [v & 127, v >> 7 & 127]


class Msg:
    def __init__(self, type, data=(), note=0, velocity=0):
        self.type, self.data, self.note, self.velocity = type, tuple(data), note, velocity


class Keyboard:
    """both ports. J-PRO's three presets; the peak grows with the notes, less with voices on the second core"""
    def __init__(self, two, gone_at=None):
        self.two, self.gone_at, self.out, self.down, self.top, self.set, self.reqs = two, gone_at, [], set(), 0, 127, []
        self.cases = 0

    def iter_pending(self):
        q, self.out = self.out, []
        return iter(q)

    def poll(self):
        return self.out.pop(0) if self.out else None

    def reply(self, cmd, data):
        assert all(0 <= x < 128 for x in data)
        self.out.append(Msg("sysex", HDR + [cmd] + data))

    def send(self, m):
        if m.type == "note_on":
            self.down.add(m.note)
            self.top = max(self.top, len(self.down))
        elif m.type == "note_off":
            self.down.discard(m.note)
        else:
            assert list(m.data[:3]) == HDR
            self.sysex(m.data[3], list(m.data[4:]))

    def sysex(self, cmd, a):
        if cmd == yl.PING:
            self.reply(cmd, [1])
        elif cmd == yl.YEI_NOW:
            self.reply(cmd, b14(321))
        elif cmd == yl.YEI_LOAD:
            p = a[0] | a[1] << 7
            self.reply(cmd, a + [0 if 320 <= p < 323 else 1])
        elif cmd == yl.YEI_LOADSTAT:
            self.reqs.append(a)
            if self.two and len(a) in (2, 3):
                self.set, a = -1 if a[1] == 127 else min(a[1], 8), a[:1]
            if len(a) != 1 or a[0] > 1:
                return                                  # (no reply: as the one-core build with two bytes)
            lent = (self.top * 5 + 4) // 8 if self.set in (-1, 127) else self.set
            lent = min(lent, max(self.top - 1, 0)) if self.two and self.top > 1 else 0
            us = 300 + 400 * max(self.top - lent, lent)
            r = [1, us * 100 // 2902 & 127] + b14(us) + b14(2902) + b14(int(us > 2902)) + b14(0) + b14(0)
            if self.two:
                on = self.gone_at is None or self.cases < self.gone_at
                r += [int(on), 0 if on else 2] + b14(200 * lent) + b14(35) + b14(4000 if lent else 0) + b14(int(not on))
            self.reply(cmd, r)
            if a[0]:
                self.top = 0
                self.cases += 1


def run(kb, *args):
    mido = types.ModuleType("mido")
    mido.Message = Msg
    mido.get_input_names = mido.get_output_names = lambda: ["Felucca MIDI 1"]
    mido.open_input = mido.open_output = lambda name: kb
    sys.modules["mido"] = mido
    clock = [0.0]

    def sleep(s):
        clock[0] += s
    yl.time = types.SimpleNamespace(time=lambda: clock[0], sleep=sleep)
    fd, path = tempfile.mkstemp(suffix=".csv")
    os.close(fd)
    argv, sys.argv = sys.argv, ["yei_load.py", "--synth", "J-PRO", "-o", path, *args]
    out, sys.stdout = sys.stdout, open(os.devnull, "w")
    err = None
    try:
        yl.main()
    except SystemExit as e:
        err = e.code
    finally:
        sys.stdout.close()
        sys.stdout, sys.argv = out, argv
    rows = list(csv.DictReader(open(path)))
    os.unlink(path)
    return rows, err


fails = 0


def ck(ok, what):
    global fails
    print("yei load: %-88s %s" % (what, "ok" if ok else "FAIL"))
    fails += not ok


C1 = ["c1_on", "c1_why", "c1_peak_us", "c1_wait_us", "c1_blocks", "c1_lost"]

kb = Keyboard(False)
rows, err = run(kb, "--quick")
ck(err is None and len(rows) == 3 * 8, "one core, --quick: 3 sounds x 8 cases (%d rows)" % len(rows))
ck(all(r[k] == "" for r in rows for k in C1 + ["c1v"]), "one core: the second core's columns and c1v empty")
ck(all(len(a) == 1 for a in kb.reqs), "one core: never asked with a second byte")
ck([int(r["peak_us"]) for r in rows[:8]] == [300 + 400 * n for n in range(1, 9)], "one core: the longest buffers as answered")
ck([r["late"] for r in rows[:8]] == ["0"] * 6 + ["1"] * 2, "one core: the late buffers as answered")

rows, err = run(Keyboard(False), "--quick", "--c1v", "0,auto")
ck(not rows and "one-core build" in str(err), "one core with --c1v: it says so and measures nothing")

kb = Keyboard(True)
rows, err = run(kb, "--quick")
ck(err is None and len(rows) == 24 and all(r["c1v"] == "" and r["c1_on"] == "1" for r in rows), "two cores, no --c1v: "
   "read, c1v empty")
ck(all(len(a) == 1 for a in kb.reqs), "two cores, no --c1v: the setting not touched")
r = rows[7]
ck([r[k] for k in C1] == ["1", "0", "1000", "35", "4000", "0"], "two cores, 8 notes: %s" % [r[k] for k in C1])

kb = Keyboard(True)
rows, err = run(kb, "--quick", "--c1v", "0,auto,4")
ck(err is None and len(rows) == 3 * 8 * 3, "two cores, --c1v 0,auto,4: every case three times (%d rows)" % len(rows))
ck([r["c1v"] for r in rows[:6]] == ["0", "auto", "4"] * 2, "the c1v column")
ck([r["c1_peak_us"] for r in rows if r["notes"] == "8"][:3] == ["0", "1000", "800"], "each case with its setting")
ck([a for a in kb.reqs if a[0] == 1][:3] == [[1, 0, 0], [1, 127, 0], [1, 4, 0]], "the setting goes with the reset")
ck(kb.reqs[-1] == [0, 127, 0], "left on its own share at the end")
kb = Keyboard(True)
rows, err = run(kb, "--quick", "--c1v", "auto,auto+fx")
ck([r["c1v"] for r in rows[:2]] == ["auto", "auto+fx"] and [a for a in kb.reqs if a[0] == 1][:2] == [[1, 127, 0], [1, 127, 1]],
   "auto+fx: the effects on the second core too")

rows, err = run(Keyboard(True), "--c1v", "0,auto", "--reps", "2")
ck(err is None and len(rows) == 3 * 2 + 2 * 8 * 2 * 2, "two cores, the long run: 8 notes, then the two dearest (%d rows)"
   % len(rows))

rows, err = run(Keyboard(True, gone_at=5), "--quick")
ck([(r["c1_on"], r["c1_why"], r["c1_lost"]) for r in rows[3:6]] == [("1", "0", "0"), ("0", "2", "1"), ("0", "2", "1")],
   "the second core given up in the middle of a run: c1_on 0, c1_why 2, c1_lost 1 from there")

for bad in ("9", "", "x,1"):
    err_, sys.stderr = sys.stderr, open(os.devnull, "w")
    rows, err = run(Keyboard(True), "--c1v", bad)
    sys.stderr.close()
    sys.stderr = err_
    ck(err == 2 and not rows, "--c1v %r refused" % bad)
print("yei load:", "FAILED" if fails else "all ok")
sys.exit(fails != 0)
