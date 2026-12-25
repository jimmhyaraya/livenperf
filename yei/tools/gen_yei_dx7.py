#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
"""LIVEnPERF Yei Edition: J-DX7's factory patches and presets -> firmware/src/yei_dx7_patches.h (committed: the
firmware build needs no step for it; run this again after editing the sounds below).

    python3 tools/gen_yei_dx7.py [OUT.h]        write the header (default firmware/src/yei_dx7_patches.h)
    python3 tools/gen_yei_dx7.py --check        1 if the header is not what this file gives
    python3 tools/gen_yei_dx7.py --list         the presets, one a line

Every sound here was written for the Yei Edition, from the arithmetic of FM (ratios, indices, envelope times): no
factory ROM voice or cartridge of any instrument, no third-party bank, and none of Felucca's F1..F8 (the FM-1's own
patches stay in tools/gen_fm6_patches.py, which the Yei build does not include). The data layout is the generic
128-byte packed 6-operator voice (je_dx7.c fm6_unpack), so a preset is a patch plus the macros of je_dx7.c.
The voices LIVEnPERF offers too are in shared/engines/je_dx7_voices.h: one of the same bytes is written as its macro.

A sound: S(name, alg, [OP1 .. OP6], fb, ...) with op(level, ratio, rates, levels, ...). Operators are written OP1 first;
the packed record starts with OP6. Levels 0..99 (a modulator's 99 is an index of about 13, 8 less halves it; a
carrier's 8 less is 6 dB less); rates 0..99 (99 at once; a decay at 50 is about 65 dB a second, 6 less halves it).
"""
import math
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "firmware" / "src" / "yei_dx7_patches.h"
SHARED = next((p for p in (ROOT.parent / "shared" / "engines" / "je_dx7_voices.h",     # (as firmware/src/je.h JE_SRC)
                          ROOT / "firmware" / "shared_engines" / "je_dx7_voices.h") if p.exists()))
CURVE = {"-lin": 0, "-exp": 1, "+exp": 2, "+lin": 3}
WAVE = {"tri": 0, "sawdn": 1, "sawup": 2, "square": 3, "sine": 4, "sh": 5}


def op(ol, f=1.0, r=(99, 99, 99, 99), l=(99, 99, 99, 0), det=0, vel=0, ams=0, rs=0, bp=39, ld=0, rd=0, lc="-lin",
       rc="-lin", hz=None):
    """an operator. ol: its level; f: its ratio (0.5, 1 .. 31, with a fine part), or hz: a fixed frequency (1 .. 9772);
    r, l: the envelope's four rates and levels; det -7..7; vel 0..7 (velocity); ams 0..3 (the patch LFO's tremolo);
    rs 0..7 (shorter up the keyboard); the level scaling around bp (39 = middle C): ld / rd its depths below / above,
    lc / rc their curves"""
    if hz is not None:
        lg = math.log10(hz)
        fc = min(3, int(lg))
        ff = min(99, max(0, round((lg - fc) * 100)))
        mode = 1
    else:
        fc = int(f) if f >= 1 else 0
        base = fc if fc else 0.5
        ff = round((f / base - 1) * 100)
        assert 0 <= fc <= 31 and 0 <= ff <= 99, f
        mode = 0
    assert 0 <= ol <= 99 and -7 <= det <= 7 and 0 <= vel <= 7 and 0 <= ams <= 3 and 0 <= rs <= 7
    assert all(0 <= x <= 99 for x in (*r, *l, bp, ld, rd))
    return dict(r=tuple(r), l=tuple(l), ol=ol, fc=fc, ff=ff, det=det + 7, mode=mode, kvs=vel, ams=ams, rs=rs, bp=bp,
                ld=ld, rd=rd, lc=CURVE[lc], rc=CURVE[rc])


OFF = op(0)                                    # an operator the sound does not use


def ix(i):
    """the level of a modulator for a modulation index of i (radians: 99 is about 13.1, every 8 less a half)"""
    return max(0, min(99, round(99 + 8 * math.log2(i / 13.1))))


def voice(name, alg, ops, fb=0, sync=1, pr=(99, 99, 99, 99), pl=(50, 50, 50, 50), lfs=35, lfd=0, lpmd=0, lamd=0,
          lks=1, lfw="sine", lpms=0, octave=0):
    """the 155-byte single voice (the sixth operator first); alg 1..32; octave: the patch's transpose"""
    assert len(ops) == 6 and 1 <= alg <= 32 and len(name) <= 10 and 0 <= fb <= 7
    v = []
    for o in reversed(ops):
        v += list(o["r"]) + list(o["l"]) + [o["bp"], o["ld"], o["rd"], o["lc"], o["rc"], o["rs"], o["ams"],
                                            o["kvs"], o["ol"], o["mode"], o["fc"], o["ff"], o["det"]]
    v += list(pr) + list(pl) + [alg - 1, fb, sync, lfs, lfd, lpmd, lamd, lks, WAVE[lfw], lpms, 24 + 12 * octave]
    v += [ord(c) for c in name.upper().ljust(10)]
    assert len(v) == 155
    return v


def pack(v):
    """155 -> the 128-byte record (je_dx7.c fm6_pack)"""
    b = []
    for k in range(6):
        o = v[k * 21:k * 21 + 21]
        b += o[0:11]
        b += [(o[11] & 3) | (o[12] & 3) << 2, (o[13] & 7) | (o[20] & 15) << 3, (o[14] & 3) | (o[15] & 7) << 2,
              o[16], (o[17] & 1) | (o[18] & 31) << 1, o[19]]
    b += v[126:135]
    b += [(v[135] & 7) | (v[136] & 1) << 3]
    b += v[137:141]
    b += [(v[141] & 1) | (v[142] & 7) << 1 | (v[143] & 7) << 4, v[144]]
    b += v[145:155]
    assert len(b) == 128 and all(0 <= x < 128 for x in b)
    return b


SOUNDS = []


def S(name, alg, ops, fb=0, level=104, dtun=0, mono=0, cho=0, rev=0, dly=0, x=None, env=(0, 64, 64, 64), **kw):
    """a preset: its patch (voice()) and the rest of its sound. level: P_LEVEL (written by
    tools/yei_levels.py: every preset as loud as the other synths', 4 notes clean at VOLUME 10); dtun: the DETUNE macro; mono: LEGATO; cho rev dly: the sends;
    x: up to four more track parameters {"P_LD_PIT": 4, ..}; env: the faders (0 64 64 64: the patch's envelopes)"""
    x = x or {}
    assert len(name) <= 12 and len(x) <= 4 and 0 <= level <= 127 and 0 <= dtun <= 127
    assert all(-128 <= val <= 127 for val in x.values())
    SOUNDS.append(dict(name=name, alg=alg, fb=fb, level=level, dtun=dtun, mono=mono, cho=cho, rev=rev, dly=dly, x=x,
                       env=env, v=voice(name[:10], alg, ops, fb=fb, **kw)))


# the 64 sounds: S(...) lines (DX7_SOUNDS=file: another file's, while trying things out)
exec(Path(os.environ.get("DX7_SOUNDS") or Path(__file__).with_name("yei_dx7_sounds.py")).read_text())

INIT = voice("INIT", 1, [op(99, r=(99, 99, 99, 99), l=(99, 99, 99, 0))] + [OFF] * 5)


def c_rows(b):
    return ",\n".join("     " + ", ".join(f"{x:3d}" for x in b[i:i + 16]) for i in range(0, len(b), 16))


def shared():
    """the voices LIVEnPERF offers too (shared/engines/je_dx7_voices.h): their bytes -> the macro"""
    t = re.sub(r"/\*.*?\*/", "", SHARED.read_text(), flags=re.S).replace("\\\n", "")
    return {tuple(int(x) for x in b.split(",")): m for m, b in re.findall(r"#define (DX7V_\w+)\s*\{([^}]*)\}", t)}


def header():
    sh = shared()
    n = len(SOUNDS)
    assert os.environ.get("DX7_DEV") or (n % 8 == 0 and 32 <= n <= 64), n   # (DX7_DEV=1: any number, while writing them)
    assert len({s["name"] for s in SOUNDS}) == n, "two presets of one name"
    L = ["/* SPDX-License-Identifier: GPL-3.0-only",
         " * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */",
         "/* generated by tools/gen_yei_dx7.py (edit tools/yei_dx7_sounds.py, run it again): LIVEnPERF Yei Edition,",
         " * J-DX7's own factory patches (the generic 128-byte packed 6-operator voice, je_dx7.c fm6_unpack) and its",
         " * presets. Written for the Yei Edition: no factory ROM voice of any instrument, no third-party bank. */",
         "#ifndef YEI_DX7_PATCHES_H", "#define YEI_DX7_PATCHES_H",
         f"#define FM6_NFACTORY {n}",
         "static const uint8_t FM6_INIT[128] = {", c_rows(pack(INIT)), "};",
         f"static const uint8_t FM6_FACTORY[{n}][128] = {{"]
    for i, s in enumerate(SOUNDS):
        m = sh.get(tuple(pack(s["v"])))
        L += [f"    {m}, /* {i + 1} {s['name']} */"] if m else [f"    {{/* {i + 1} {s['name']} */", c_rows(pack(s["v"])) + "},"]
    L += ["};",
          "/* {ALG, FB, MLVL, MRAT, MEG, VMOD, DTUN, SLOT}; ATK DEC SUS REL (0 64 64 64: the patch's own envelopes); the",
          " * sends: chorus only unless a preset says so (dry, as the Yei's other classics) */",
          f"static const preset_t DX7_PRESETS[{n}] = {{"]
    for i, s in enumerate(SOUNDS):
        e = s["env"]
        L.append(f'    {{"{s["name"]}", {{{s["alg"]}, {s["fb"]}, 0, 0, 0, 0, {s["dtun"]}, {i}}}, '
                 f'{{{e[0]}, {e[1]}, {e[2]}, {e[3]}}}, 0, {s["mono"]}, FX(0, {s["cho"]}, {s["dly"]}, {s["rev"]})}},')
    L += ["};",
          "/* each preset's LEVEL (tools/yei_levels.py) and up to four more track parameters",
          " * (id + 1, value; 0: none), set with its patch (eng_fm6.c fm6_track_loaded) */",
          f"static const uint8_t DX7_LV[{n}] = {{"]
    for i in range(0, n, 16):
        L.append("    " + ", ".join(str(s["level"]) for s in SOUNDS[i:i + 16]) + ",")
    L += ["};", f"static const yei_px_t DX7_X[{n}] = {{"]
    for s in SOUNDS:
        prs = [f"{k} + 1, {val}" for k, val in s["x"].items()]
        L.append("    {{" + (", ".join(prs) if prs else "0") + "}},")
    L += ["};", "#endif"]
    return "\n".join(L) + "\n"


if __name__ == "__main__":
    a = sys.argv[1:]
    if a and a[0] == "--list":
        for i, s in enumerate(SOUNDS):
            print(f"{i + 1:2d} {s['name']:<12s} alg {s['alg']:2d} fb {s['fb']} level {s['level']}")
    elif a and a[0] == "--check":
        sys.exit(0 if OUT.read_text() == header() else 1)
    else:
        out = Path(a[0]) if a else OUT
        out.write_text(header())
        print(f"yei dx7: {len(SOUNDS)} presets -> {out}")
