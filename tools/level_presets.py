#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Measures every factory preset and writes firmware/src/preset_trim.h: a level trim per preset
(1/2 dB, the steps of LEVEL), so every sound comes out as loud as the others at the same LEVEL.
Loudness: ITU-R BS.1770 integrated (gated) over a phrase that fits the sound (tests/preset_level.c:
a bass line, held chords, comping or a melody).

  cc -O2 -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/preset_level.c -lm -o build/host/preset_level
  build/host/preset_level build/host/presets.wav build/host/presets.txt build/host/presets.raw 0 quiet
  tools/level_presets.py build/host/presets.raw build/host/presets.txt [ENGINE]
  (rebuild and run it again until nothing moves: the trims add to the ones in preset_trim.h)
  ENGINE: only that engine's presets are measured again (a new engine: the others keep their trims, so
  their golden renders do not move; SLOOP 2.4: FM6 = 9).
LIVEnPERF 1.2: measured with MASTER 12 dB down ("0 quiet" above; QUIET here adds the 12 dB back), so the master's
limiter never acts. Measured through it, a short loud chord sound never reached the target: its trim climbed to the
top of the table (+23) and it then sat on the limiter at any velocity (as loud played soft as hard).
Needs numpy and scipy."""
import re
import sys
from pathlib import Path

import numpy as np
from scipy.signal import lfilter

FS, CTL = 44100, 32
SEG = (FS * 9 // 2) // CTL * CTL + (FS // 4) // CTL * CTL
OUT = Path(__file__).resolve().parent.parent / "firmware/src/preset_trim.h"
QUIET = 20 * np.log10(4096 / 1024)            # (1.2) preset_level's "quiet": MASTER 1024 of 4096
BOOK, BOOK_AT = OUT.parent / "lnp_cz_trim.h", (2, 17)   # (2.7) J-CZ1's own forty, from its preset 17 on: a table of theirs
TARGET = -15.0                                 # LUFS (integrated), at the default LEVEL
ROLE = {0: 0.0, 1: -1.0, 2: 0.0, 3: 0.0, 4: 0.0, 5: 0.0}   # bass, chords held (pads, organs), comping, melody, one-key chords, SLICE in order
SKIP = {"GM KIT"}                              # (the drum map on a synth track: as it is)
SKIP |= {"VIBES", "BELL"}                      # (REZO, 2.1 prototype: struck plates that ring on; their trims from a
                                               # held chord's peak on the host and the Elite, 2026-12-16, kept as set)


# (2.4, Jim 2026-12-22) held, these come out far over the others at the same key (the phrase cuts them, or plays one key
# for a chord): half the difference taken off, dB. (engine, name)
HELD = {(3, "CHIP CHORD"): -2.5, (3, "MIN STAB"): -2.0, (10, "SITAR"): -2.5, (16, "CELLO BASS"): -3.0, (20, "STUTTER"): -4.0,
        (23, "DREAM BELL"): -6.0, (24, "BANDONEON"): -2.0, (24, "BASSOON"): -3.0}

FLAGGED = {26: "LNP_CUERPO"}                   # (2.1 prototype) an engine behind its flag: its row too, so a build
                                               # without it keeps its table (and its .bin) as before


def pt_engines(neng):
    base = min([e for e in FLAGGED if e < neng] + [neng])
    return f"({base}u" + "".join(f" + ({FLAGGED[e]} ? 1u : 0u)" for e in range(base, neng) if e in FLAGGED) + ")"


def lufs(x):
    b1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]
    a1 = [1, -1.69065929318241, 0.73248077421585]
    b2, a2 = [1, -2, 1], [1, -1.99004745483398, 0.99007225036621]
    k = lfilter(b2, a2, lfilter(b1, a1, x)) ** 2
    w, h = int(0.4 * FS), int(0.1 * FS)
    bl = np.array([k[i:i + w].mean() for i in range(0, len(k) - w, h)])
    bl = bl[bl > 1e-7]
    if not len(bl):
        return None
    g = bl[10 * np.log10(bl) - 0.691 > -70]
    rel = 10 * np.log10(g.mean()) - 0.691 - 10
    g = g[10 * np.log10(g) - 0.691 > rel]
    return 10 * np.log10(g.mean()) - 0.691


def main(raw, rep, only=None):
    rows = [l.split(None, 3) for l in Path(rep).read_text().splitlines()]
    d = np.fromfile(raw, np.int32).astype(float) / 32768.0
    old = {}
    for f in (OUT, BOOK):
        for e, name, v in re.findall(r"/\* (\d+)\.\d+ (.*?) \*/ (-?\d+)", f.read_text() if f.exists() else ""):
            old[(int(e), name)] = int(v)              # (by name: presets may move in their table)
    book = []
    neng = max(int(r[0]) for r in rows) + 1
    pmax = 32
    tab = [[0] * pmax for _ in range(neng)]
    names = [[""] * pmax for _ in range(neng)]
    for i, (e, p, role, name) in enumerate(rows):
        e, p, role = int(e), int(p), int(role)
        mine = e == BOOK_AT[0] and p >= BOOK_AT[1]
        assert mine or p < pmax, name
        if not mine:
            names[e][p] = name
        L = lufs(d[i * SEG:(i + 1) * SEG])
        L = None if L is None else L + QUIET
        t = old.get((e, name), 0)
        if L is not None and (name not in SKIP or (e, name) in ((4, "VIBES"), (9, "VIBES"))) and (only is None or e == only or name == only):
            t += int(round((TARGET + ROLE[role] + HELD.get((e, name), 0.0) - L) * 2))
        t = max(-40, min(23, t))               # (LEVEL 104 + 23 = 127: the top of the table)
        if mine:
            book.append(f"/* {e}.{p} {name} */ {t}")
        else:
            tab[e][p] = t
    lines = ["/* generated by tools/level_presets.py: the level trim of each factory preset, 1/2 dB */",
             "#pragma once", f"#define PT_ENGINES {pt_engines(neng)}", f"#define PT_MAX {pmax}u",
             "static const int8_t PRESET_TRIM[PT_ENGINES][PT_MAX] = {"]
    for e in range(neng):
        cells = [f"/* {e}.{p} {names[e][p] or '-'} */ {tab[e][p]}" for p in range(pmax) if names[e][p]]
        row = "    {" + ", ".join(cells) + "},"
        lines += [f"#if {FLAGGED[e]}", row, "#endif"] if e in FLAGGED else [row]
    lines.append("};")
    OUT.write_text("\n".join(lines) + "\n")
    BOOK.write_text("/* generated by tools/level_presets.py: preset_trim.h's, of J-CZ1's own forty tones (eng_phase.c) */\n"
                    f"static const int8_t CZ_BOOK_TRIM[{len(book)}] = {{\n    " + ",\n    ".join(
                        ", ".join(book[i:i + 5]) for i in range(0, len(book), 5)) + "};\n")
    print(f"{len(rows)} presets levelled -> {OUT}")


if __name__ == "__main__":
    a = sys.argv[3] if len(sys.argv) > 3 else None   # (an engine number, or a preset name: LIVEnPERF 1.1, INIT)
    main(sys.argv[1], sys.argv[2], int(a) if a and a.lstrip('-').isdigit() else a)
