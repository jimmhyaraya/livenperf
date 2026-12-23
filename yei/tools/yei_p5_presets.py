#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""J-PRO: the original's factory programs, from the table of their panel settings (switches 0/1, knobs 0..10),
into firmware/src/yei_p5_patches.h.   tools/yei_p5_presets.py TABLE.xlsx [LEVELS] > firmware/src/yei_p5_patches.h"""
import math, sys, openpyxl
NAMES = ["Brass", "Low Strings", "Muted Clav", "Perc E.Piano", "Flutes", "Harpsichord", "Sync I", "Perc Organ",
         "Uni Glide", "Harmonium", "Organ Res", "Toy Piano", "Trumpet Flt", "Filter Mod", "Reed Organ", "Brass Fifths",
         "Pipe Flutes", "Sync II", "Elec Piano", "High Strings", "Oct Sawteeth", "Release Rpt", "Delayed Harm", "Echo Repeat",
         "Pulse W Mod", "Slow SyncSwp", "Fourths Res", "Sweep Harm", "Slow Sync", "Random Arp", "Saw Arp", "Clang Bells",
         "Alien", "Noise Sweep", "Desc Bells", "Desc PW Mod", "Helicopter", "Reson Bells"]
IDS = ["P_E0", "P_E1", "P_E2", "P_E3", "P_E4", "P_E5", "P_E6", "P_E7", "P_ATK", "P_DEC", "P_SUS", "P_REL", "P_ED_FLT",
       "P_FM1_ATK", "P_FM1_DEC", "P_FM1_SUS", "P_FM1_REL", "P_FM2_DEC", "P_FM2_SUS", "P_FM2_REL", "P_ED_FX", "P_FM3_DEC",
       "P_FM3_ATK", "P_FM4_REL", "P_FM4_DEC", "P_FM3_REL", "P_FM4_ATK", "P_LWAVE", "P_LRATE", "P_LD_SHP", "P_LD_PIT",
       "P_LD_FLT", "P_VOICE", "P_GLIDE", "P_TRANS", "P_LEVEL"]
cl = lambda v, a=0, b=127: int(max(a, min(b, round(v))))
T = lambda k: 0.6 * 10 ** ((k - 5.8) * 0.4)                   # the original's time knobs, s (one recording: 5.8 = 0.6 s)
atk = lambda k: 0 if k < 0.3 else cl(64 + 8 * math.log2(T(k) / 0.069))    # (measured here: 64 = 0.07 s, twice a 8)
rel = lambda k: 0 if k < 0.3 else cl(64 + 10 * math.log2(T(k) / 0.019))
st = lambda k: int(round(k * 4.8))                            # FREQUENCY: semitones, 10 = four octaves; 2.4 = the key
LV = [int(x) for x in open(sys.argv[2]).read().split()] if len(sys.argv) > 2 else [84] * 38   # (levels: measured)
SKIP = {"Alien", "Helicopter", "Reson Bells"}     # (the filter singing by itself, a 5 s swell: not yet)
rows = list(openpyxl.load_workbook(sys.argv[1], data_only=True).active.iter_rows(values_only=True))
h = rows[3]
out = []
for n, row, lv in zip(NAMES, rows[4:42], LV):
    if n in SKIP:
        continue
    r = {a: (b or 0) for a, b in zip(h, row)}
    bw = [k for k, w in enumerate(("B SAW", "B TRI", "B PLS")) if r[w]]
    aw = r["A SAW"] or r["A PLS"]
    low = r["LO FREQ"] or not r["B KBD"]
    a, b = st(r["A FREQ"]), st(r["B FREQ"])
    base = a if low or not (bw or r["SYNC"]) else min(a, b)
    more = (1 if r["A SAW"] and r["A PLS"] else 0) | sum(2 << k for k in bw[1:]) | (16 if r["WM>PW B"] else 0)
    mxa, mxb = (r["MIX A"] if aw else 0), (r["MIX B"] if bw and not r["LO FREQ"] else 0)
    mx = max(mxa, mxb, 0.1)
    pmd = (1 if r["PM>FREQ A"] else 0) | (2 if r["PM>PW A"] else 0) | (4 if r["PM>FILT"] else 0)
    rl = (lambda k: rel(k)) if r["RELEASE"] else (lambda k: 40)       # RELEASE off: the short one
    v = dict(P_E0=(1 if r["A PLS"] and not r["A SAW"] else 0) + (2 if r["SYNC"] else 0),
             P_E1=3 if r["LO FREQ"] else (bw[0] if bw else 0),
             P_E2=cl(r["B FREQ"] * 3.6, 0, 36) if low else cl(b - base, 0, 36), P_E3=cl(127 * mxb / mx),
             P_E4=cl(r["PM FILT ENV"] * 12.7) if pmd else 0, P_E5=0,
             P_E6=cl(118 + (r["CUTOFF"] - 5.6) * 14 - (0 if r["F KBD"] else 28)), P_E7=cl(r["RES"] * 12.7),
             P_ATK=atk(r["V A"]), P_DEC=rel(r["V D"]), P_SUS=cl(r["V S"] * 12.7), P_REL=rl(r["V R"]),
             P_ED_FLT=cl(r["F ENV AMT"] * 6.3, 0, 63),
             P_FM1_ATK=atk(r["F A"]), P_FM1_DEC=rel(r["F D"]), P_FM1_SUS=cl(r["F S"] * 12.7), P_FM1_REL=rl(r["F R"]),
             P_FM2_DEC=2 if r["F KBD"] else 1, P_FM2_SUS=cl(127 * mxa / mx), P_FM2_REL=cl(r["NOISE"] * 12.7),
             P_ED_FX=cl((r["A PW"] - 5) * 10.5, -64, 63), P_FM3_DEC=cl(64 + (r["B PW"] - 5) * 10.5, 1, 127), P_FM3_ATK=more,
             P_FM4_REL=cl(r["B FINE"] * 12.7), P_FM4_DEC=cl(a - base, 0, 48), P_FM3_REL=pmd,
             P_FM4_ATK=cl(r["PM OSC B"] * 12.7) if pmd else 0,
             P_LWAVE=1 if r["LFO SAW"] else 2 if r["LFO SQ"] else 0,
             P_LRATE=cl(64 + 16 * math.log2(0.04 * 500 ** (r["LFO FREQ"] / 10) / 1.45)),
             P_LD_SHP=25 if (r["WM>PW A"] or r["WM>PW B"]) else 0, P_LD_PIT=0, P_LD_FLT=0,   # (the wheel's: at rest but the width)
             P_VOICE=3 if r["UNISON"] else 0, P_GLIDE=cl(r["GLIDE"] * 8) if r["UNISON"] and r["GLIDE"] > 0.5 else 0,
             P_TRANS=cl(base - 12, -24, 36), P_LEVEL=lv)
    out.append((n, [v[i] for i in IDS]))
print("/* SPDX-License-Identifier: GPL-3.0-only */")
print("/* J-PRO: the original's factory programs as its panel had them (tools/yei_p5_presets.py; do not edit) */")
print("#define P5_N %du" % len(out))
print("static const uint8_t P5_ID[] = {%s};" % ", ".join(IDS))
print("#define P5_PRESETS \\")
for n, _ in out:
    print('    {"%s", {0, 0, 7, 60, 0, 0, 70, 16}, {0, 64, 127, 20}, 0, 0, FX(0, 0, 0, 0)}, \\' % n)
print("")
print("static const int8_t P5_V[P5_N][sizeof P5_ID] = {")
for n, v in out:
    print("    {%s},   /* %s */" % (", ".join(str(x) for x in v), n))
print("};")
