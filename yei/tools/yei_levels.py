#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
"""LIVEnPERF Yei Edition: the LEVEL of every factory preset of the 11 synths, from how loud each one is.

    python3 tools/yei_levels.py                 measure (tests/yei_level_test.c) and print what would change
    python3 tools/yei_levels.py --apply         .. and write it into the sources (then rebuild; run it again to see)
    python3 tools/yei_levels.py --curve         the trade-off: presets held down by their peaks against the loudness
    python3 tools/yei_levels.py --tsv FILE      the measurement from FILE (yei_level_test tsv), not measured again

After a change of an engine's sound or a new preset: run it with --apply, listen, commit. The target, the bands and the
peak a chord of 4 may reach are tests/yei_level_test.c's (its first line of output): one place.

The rule (JJ: every preset as loud, and 4 notes at once clean at VOLUME 10):
  1. each synth moves as a whole until its median preset is at the target loudness;
  2. inside it the differences stay, up to the band (3 LU either side for the J-106, 2 for the others): only what is
     further out moves, to the band's edge;
  3. a preset whose chord of 4 (velocity 127, VOLUME 10) would reach the limiter goes down until it does not, whatever
     its loudness: those are the quiet ones, printed as "peaks".
Only LEVEL moves (0.5 dB a step, after the voice, its drive and its filter), so the sound itself is as it was. A preset
already inside the rule keeps its LEVEL: running it twice changes nothing.

Where each LEVEL lives: J-106 firmware/src/juno_levels.h (steps added to the original patch's own in juno_patches.h,
which stays as generated); J-MINI J-PRO J-C80 J-FISA their *_X tables; J-B3 J-BEAT engines.c TONE_LV DRUM_LV; J-CZ1
eng_phase.c CZ_X and tools/gen_cz_book.py LEVELS; J-OBX eng_obx.c OBX_X; J-8 tools/gen_j8_presets.py LEVELS and ju8_presets.h; J-DX7
tools/yei_dx7_sounds.py (gen_yei_dx7.py makes the header)."""
import argparse
import math
import os
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "firmware" / "src"
WHEEL_P0 = 5                                    # eng_wheel.c WHEEL_COMBO_P0


def measure():
    """tests/yei_level_test.c built and run: its rows (dicts) and its rule"""
    with tempfile.TemporaryDirectory() as d:
        exe = os.path.join(d, "yei_level_test")
        subprocess.check_call([os.environ.get("CC", "cc"), "-O2", "-w", "-Ibuild/gen", "-Ifirmware/src", "-Itests",
                               "-o", exe, "tests/yei_level_test.c", "-lm"], cwd=ROOT)
        return subprocess.check_output([exe, "tsv"], cwd=ROOT, text=True)


def parse(text):
    """'# rule' lines: limit dBFS; list name target band. Then the header and a row a preset"""
    limit, syn, head, rows = None, {}, None, []
    for ln in text.splitlines():
        a = ln.split("\t")
        if a[0] == "#limit":
            limit = float(a[1])
        elif a[0] == "#synth":
            syn[int(a[1])] = dict(name=a[2], target=float(a[3]), band=float(a[4]))
        elif head is None:
            head = a
        else:
            r = dict(zip(head, a))
            for k in r:
                if k != "name":
                    r[k] = float(r[k])
            for k in ("list", "num", "pi", "level"):
                r[k] = int(r[k])
            rows.append(r)
    return limit, syn, rows


def plan(limit, syn, rows, target=None):
    """each row's new LEVEL (r["new"]) and why (r["why"]: "" kept, "synth" moved with it, "band", "peaks", "max")"""
    for l, s in syn.items():
        q = [r for r in rows if r["list"] == l]
        T = s["target"] if target is None else target + s["target"] - syn[0]["target"]
        if not q:
            continue
        free = [r["lufs"] for r in q if abs(r["peak"] - limit) > 0.75]      # (not the ones already at the limiter)
        if 2 * len(free) < len(q):
            free = [r["lufs"] for r in q]
        off = T - statistics.median(free)
        med = T - statistics.median(r["lufs"] for r in q)
        if abs(med) > 1.0 and abs(off) <= 1.0 and s["name"] != "J-BEAT":
            off = med                           # (many held down by their peaks: the others make up for them)
        if abs(off) <= 1.0:                     # the synth is where it should be: only what is out of the rule moves
            off = 0.0
        for r in q:
            want = r["lufs"] + off
            r["why"] = "synth" if off else ""
            lo, hi = T - s["band"], T + s["band"]
            slack = 0.0 if off else 0.3
            if want < lo - slack or want > hi + slack:
                want, r["why"] = min(max(want, lo), hi), "band"
            d = want - r["lufs"]
            step = int(math.floor(2 * d + 0.5))
            room = limit - r["peak"]            # what the chord leaves under the limiter
            if step * 0.5 > room + (0.0 if off or r["why"] else 0.26):
                step, r["why"] = int(math.floor(2 * room + 1e-6)), "peaks"
            new = r["level"] + step
            if new > 127:
                new, r["why"] = 127, "max"
            r["new"] = max(1, new)
            r["to"] = r["lufs"] + (r["new"] - r["level"]) * 0.5
            r["short"] = (T + max(-s["band"], min(s["band"], r["lufs"] + off - T))) - r["to"]
    return rows


# ---- writing it back ----
def sub_rows(path, start, pat, vals, fmt=str):
    """in path, after the line holding start: the k-th match of pat (group 1 the number) becomes vals[k]"""
    t = path.read_text(encoding="utf-8")
    at = t.index(start)
    end = t.index("\n};", at)
    k = [0]

    def f(m):
        v = fmt(vals[k[0]])
        k[0] += 1
        return m.group(0)[:m.start(1) - m.start(0)] + v + m.group(0)[m.end(1) - m.start(0):]

    body = re.sub(pat, f, t[at:end], flags=re.M)
    if k[0] != len(vals):
        sys.exit("yei_levels: %s, %s: %d levels found, %d presets" % (path.name, start, k[0], len(vals)))
    path.write_text(t[:at] + body + t[end:], encoding="utf-8")


def sub_list(path, start, vals, end="}"):
    """the numbers between start and end (one line, or rows of 8)"""
    t = path.read_text(encoding="utf-8")
    at = t.index(start) + len(start)
    e = t.index(end, at)
    old = re.findall(r"\d+", t[at:e])
    if len(old) != len(vals):
        sys.exit("yei_levels: %s, %s: %d levels, %d presets" % (path.name, start, len(old), len(vals)))
    k = iter(vals)
    path.write_text(t[:at] + re.sub(r"\d+", lambda m: str(next(k)), t[at:e]) + t[e:], encoding="utf-8")


def juno_base():
    """the original patches' own LEVEL (juno_patches.h JUNO_X, the 7th value of a row)"""
    t = (SRC / "juno_patches.h").read_text(encoding="utf-8")
    t = t[t.index("JUNO_X[256]"):]
    return [int(m.group(1)) for m in re.finditer(r"^    \{(?:-?\d+, ){6}(-?\d+),", t, re.M)]


def juno_write(new):
    base = juno_base()
    assert len(base) == 256 == len(new)
    d = [n - b for n, b in zip(new, base)]
    L = ["/* SPDX-License-Identifier: GPL-3.0-only",
         " * Copyright (C) 2026 Jimmhy Araya */",
         "/* generated by tools/yei_levels.py: do not edit. LIVEnPERF Yei Edition: what J-106's 256 patches add to their",
         " * own VCA LEVEL (juno_patches.h JUNO_X, the original's: untouched), in LEVEL's 0.5 dB steps, so they sound as",
         " * loud as each other and the other synths and 4 notes stay clean at VOLUME 10 (tests/yei_level_test.c) */",
         "static const int8_t JUNO_LV[256] = {"]
    for i in range(0, 256, 16):
        L.append("    " + ", ".join("%d" % x for x in d[i:i + 16]) + ",   /* %d */" % (i + 1))
    (SRC / "juno_levels.h").write_text("\n".join(L + ["};", ""]), encoding="utf-8")


def apply(rows):
    """the synths measured alone: LISTS=10 (yei_level_test.c) J-OBX's, 4 J-C80's"""
    def lv(eng, p0=0):
        q = sorted((r for r in rows if r["eng"] == eng), key=lambda r: r["pi"])
        assert [r["pi"] for r in q] == list(range(p0, p0 + len(q))), eng
        return [r["new"] for r in q]
    trim = lambda v: str(v - 104)               # (the *_LV macros: LEVEL's default + the trim)
    if lv(13):
        juno_write(lv(13))
    if lv(14):
        sub_rows(SRC / "eng_ladder.c", "LADDER_X[", r"LADDER_LV\((-?\d+)\)", lv(14), trim)
    if lv(15):
        q = [r["new"] for r in sorted((r for r in rows if r["eng"] == 15), key=lambda r: r["pi"])]
        h, f = SRC / "yei_p5_patches.h", ROOT / "tools/yei_p5_levels.txt"
        t = h.read_text(encoding="utf-8").split("\n")
        ids = re.search(r"P5_ID\[\] = \{(.*?)\}", "\n".join(t)).group(1).split(", ")
        at = next(i for i, x in enumerate(t) if "P5_V[" in x) + 1
        old = f.read_text().split()
        for i in range(35):                     # (the original's 35 programs, after its own 24; the generator's list has one more, 33rd)
            v = re.findall(r"-?\d+", t[at + i].split("/*")[0])
            assert len(v) == len(ids)
            v[ids.index("P_LEVEL")] = old[i + (i >= 32)] = str(q[len(q) - 35 + i])
            t[at + i] = "    {" + ", ".join(v) + "}," + ("   " + t[at + i][t[at + i].index("/*"):] if "/*" in t[at + i] else "")
        h.write_text("\n".join(t), encoding="utf-8")
        f.write_text(" ".join(old) + "\n")
        sub_rows(SRC / "eng_polymod.c", "POLYMOD_X[", r"POLYMOD_LV\((-?\d+)\)", q[:-35], trim)
    if lv(16):
        sub_rows(SRC / "eng_dual.c", "DUAL_LVL[", r"DUAL_LV\((-?\d+)\)", lv(16), trim)
    if lv(7, WHEEL_P0):
        sub_rows(ROOT / "firmware/engines/src/eng_wheel.c", "WHEEL_X[]", r"YLVL\((\d+)\)", lv(7, WHEEL_P0))
    if lv(17):
        sub_list(SRC / "engines.c", "TONE_LV[NELEM(TONE_PRESETS)] = {", lv(17))
    if lv(10):
        sub_list(SRC / "engines.c", "DRUM_LV[NELEM(DRUM_PRESETS)] = {", lv(10))
    if lv(2):
        sub_rows(SRC / "eng_phase.c", "CZ_X[", r"^    \{(\d+),", lv(2)[:24])
    if lv(2):
        sub_list(ROOT / "tools/gen_cz_book.py", "\nLEVELS = [", lv(2)[24:], "]")
    if lv(2):
        subprocess.check_call([sys.executable, "tools/gen_cz_book.py"], cwd=ROOT)
    if lv(19):
        sub_rows(SRC / "eng_obx.c", "OBX_X[NELEM", r"^    \{(?:[^,}]+, ){15}(\d+),", lv(19))
    if lv(20):
        sub_rows(SRC / "ju8_presets.h", "JU8_X[64]", r"^    \{\{[^}]*\}, (?:-?\d+, ){16}(\d+),", lv(20))
    if lv(20):
        sub_list(ROOT / "tools/gen_j8_presets.py", "\nLEVELS = [", lv(20), "]")
    if not lv(12):
        return
    p = ROOT / "tools/yei_dx7_sounds.py"
    t, new, k = p.read_text(encoding="utf-8"), lv(12), [0]

    def f(m):
        k[0] += 1
        return "level=%d" % new[k[0] - 1]
    t = "\n".join(ln if ln.lstrip().startswith("#") else re.sub(r"\blevel=\d+", f, ln) for ln in t.split("\n"))
    if k[0] != len(new):
        sys.exit("yei_levels: yei_dx7_sounds.py: %d levels, %d presets" % (k[0], len(new)))
    p.write_text(t, encoding="utf-8")
    subprocess.check_call([sys.executable, "tools/gen_yei_dx7.py"], cwd=ROOT)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--apply", action="store_true")
    ap.add_argument("--curve", action="store_true")
    ap.add_argument("--tsv")
    ap.add_argument("--all", action="store_true", help="every preset, not only those that change")
    a = ap.parse_args()
    limit, syn, rows = parse(Path(a.tsv).read_text() if a.tsv else measure())
    if a.curve:
        print("J-106's target LUFS: presets under their place because of their peaks (all, by more than 3 dB); medians")
        for t in range(-18, -29, -1):
            plan(limit, syn, rows, t)
            n = [r for r in rows if r["why"] in ("peaks", "max") and r["short"] > 0.25]
            print("%4d: %3d of %d, %3d | %s" % (t, len(n), len(rows), sum(r["short"] > 3 for r in n), " ".join(
                "%s %.1f" % (s["name"], statistics.median([r["to"] for r in rows if r["list"] == l]))
                for l, s in syn.items())))
        return
    plan(limit, syn, rows)
    for r in rows:
        if a.all or r["new"] != r["level"]:
            print("%-7s %3d %-12s LEVEL %3d -> %3d  %6.1f -> %6.1f LUFS  peak %6.1f -> %6.1f dBFS  %s" % (
                syn[r["list"]]["name"], r["num"], r["name"], r["level"], r["new"], r["lufs"], r["to"], r["peak"],
                r["peak"] + (r["new"] - r["level"]) * 0.5, r["why"]))
    for l, s in syn.items():
        q = [r for r in rows if r["list"] == l]
        if q:
            print("%-7s median %6.1f -> %6.1f LUFS, %d of %d change, %d under their place for their peaks" % (
                s["name"], statistics.median([r["lufs"] for r in q]), statistics.median([r["to"] for r in q]),
                sum(r["new"] != r["level"] for r in q), len(q),
                sum(r["why"] in ("peaks", "max") and r["short"] > 0.25 for r in q)))
    if a.apply:
        apply(rows)
        print("yei_levels: written")


if __name__ == "__main__":
    main()
