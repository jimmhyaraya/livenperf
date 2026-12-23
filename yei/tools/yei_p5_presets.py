#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""J-PRO: the original's factory programs, from the table of their panel settings (switches 0/1, knobs 0..10),
into firmware/src/yei_p5_patches.h.   tools/yei_p5_presets.py TABLE.xlsx LEVELS tools/yei_p5_tune.txt > firmware/src/yei_p5_patches.h"""
import math, sys, openpyxl
NAMES = ["Brass", "Low Strings", "Muted Clav", "Perc E.Piano", "Flutes", "Harpsichord", "Sync I", "Perc Organ",
         "Uni Glide", "Harmonium", "Organ Res", "Toy Piano", "Trumpet Flt", "Filter Mod", "Reed Organ", "Brass Fifths",
         "Pipe Flutes", "Sync II", "Elec Piano", "High Strings", "Oct Sawteeth", "Release Rpt", "Delayed Harm", "Echo Repeat",
         "Pulse W Mod", "Slow SyncSwp", "Fourths Res", "Sweep Harm", "Slow Sync", "Random Arp", "Saw Arp", "Clang Bells",
         "Alien", "Noise Sweep", "Desc Bells", "Desc PW Mod", "Helicopter", "Reson Bells"]
IDS = ["P_E0", "P_E1", "P_E2", "P_E3", "P_E4", "P_E5", "P_E6", "P_E7", "P_ATK", "P_DEC", "P_SUS", "P_REL", "P_ED_FLT",
       "P_FM1_ATK", "P_FM1_DEC", "P_FM1_SUS", "P_FM1_REL", "P_FM2_DEC", "P_FM2_SUS", "P_FM2_REL", "P_ED_FX", "P_FM3_DEC",
       "P_FM3_ATK", "P_FM4_REL", "P_FM4_DEC", "P_FM3_REL", "P_FM4_ATK", "P_LWAVE", "P_LRATE", "P_LD_SHP", "P_LD_PIT",
       "P_LD_FLT", "P_FM4_LEVEL", "P_FM3_SUS", "P_VOICE", "P_GLIDE", "P_TRANS", "P_LEVEL"]
cl = lambda v, a=0, b=127: int(max(a, min(b, round(v))))
T = lambda k: 0.6 * 10 ** ((k - 5.8) * 0.4)                   # the original's time knobs, s (one recording: 5.8 = 0.6 s)
atk = lambda k: 0 if k < 0.3 else cl(64 + 8 * math.log2(T(k) / 0.069))    # (measured here: 64 = 0.07 s, twice a 8)
# DECAY, RELEASE: these programs' own, longer law (eng_polymod.c yei_pro_k: 165 steps of the tables' in 127)
rel = lambda k: 0 if k < 0.3 else cl((64 + 10 * math.log2(T(k) / 0.019)) * 127 / 165)
cut = lambda k: 118 + (k - 5.6) * 14                        # CUTOFF with the keyboard on (off: 28 less)
lfo = lambda k: cl(64 + 16 * math.log2(0.04 * 500 ** (k / 10) / 1.45))
# FREQUENCY: the knob is not even; what each sheet's text says its notes are (tools/yei_p5_tune.txt), 12 = the key
FQ = [(0, 0), (2.4, 12), (3, 15), (3.6, 19), (4.4, 24), (5, 30), (6, 36), (6.5, 40), (7, 43), (8, 48), (10, 60)]
TUNE = [[int(x) for x in l.split()] for l in open(sys.argv[3]) if l[0] != "#"]
LV = [int(x) for x in open(sys.argv[2]).read().split()] if len(sys.argv) > 2 else [84] * 38   # (levels: measured)
SKIP = {"Alien", "Helicopter", "Reson Bells"}     # (the filter singing by itself, a 5 s swell: not yet)
rows = list(openpyxl.load_workbook(sys.argv[1], data_only=True).active.iter_rows(values_only=True))
h = rows[3]
out = []
for n, row, lv, tn in zip(NAMES, rows[4:42], LV, TUNE):
    if n in SKIP:
        continue
    r = {a: (b or 0) for a, b in zip(h, row)}
    bw = [k for k, w in enumerate(("B SAW", "B TRI", "B PLS")) if r[w]]
    aw = r["A SAW"] or r["A PLS"]
    low = r["LO FREQ"] or not r["B KBD"] or tn[1] < 0
    a, b = tn[0], max(tn[1], 0)
    base = a if low else max(min(a, b), max(a, b) - 36)
    if a - base // 12 * 12 <= 48 and (low or b - base // 12 * 12 <= 36):
        base = base // 12 * 12                  # (QA Y70-05) TRANS by octaves: MIDI IN has no TRANS
    more = (1 if r["A SAW"] and r["A PLS"] else 0) | sum(2 << k for k in bw) | (16 if r["WM>PW B"] else 0)
    if (r["WM>FREQ A"] or r["WM>FREQ B"]) and not r["WM>FREQ A"]:
        more |= 32
    if (r["WM>FREQ A"] or r["WM>FREQ B"]) and not r["WM>FREQ B"]:
        more |= 64
    # the knobs as the sheet has them, whatever the switches make of them (bit 3: the original's POLY MOD, with no
    # destination too; bits 4, 5: A, B with no wave lit)
    pmd = (1 if r["PM>FREQ A"] else 0) | (2 if r["PM>PW A"] else 0) | (4 if r["PM>FILT"] else 0) | 8
    pmd |= (0 if aw else 16) | (0 if bw else 32) | (0 if r["RELEASE"] else 64)    # (bit 6: RELEASE off, the short one)
    v = dict(P_E0=(1 if r["A PLS"] and not r["A SAW"] else 0) + (2 if r["SYNC"] else 0),
             P_E1=3 if r["LO FREQ"] else (bw[0] if bw else 0),
             P_E2=cl(r["B FREQ"] * 3.6, 0, 36) if low else cl(b - base, 0, 36), P_E3=cl(r["MIX B"] * 12.7),
             P_E4=cl(r["PM FILT ENV"] * 12.7), P_E5=0,
             P_E6=cl(cut(r["CUTOFF"]) - (0 if r["F KBD"] else 28)), P_E7=cl(r["RES"] * 12.7),
             P_ATK=atk(r["V A"]), P_DEC=rel(r["V D"]), P_SUS=cl(r["V S"] * 12.7), P_REL=rel(r["V R"]),
             P_ED_FLT=cl(r["F ENV AMT"] * 6.3, 0, 63),
             P_FM1_ATK=atk(r["F A"]), P_FM1_DEC=rel(r["F D"]), P_FM1_SUS=cl(r["F S"] * 12.7), P_FM1_REL=rel(r["F R"]),
             P_FM2_DEC=2 if r["F KBD"] else 1, P_FM2_SUS=cl(r["MIX A"] * 12.7), P_FM2_REL=cl(r["NOISE"] * 12.7),
             P_ED_FX=cl((r["A PW"] - 5) * 10.5, -64, 63), P_FM3_DEC=cl(64 + (r["B PW"] - 5) * 10.5, 1, 127), P_FM3_ATK=more,
             P_FM4_REL=cl(r["B FINE"] * 12.7), P_FM4_DEC=cl(a - base, 0, 48), P_FM3_REL=pmd,
             P_FM4_ATK=cl(r["PM OSC B"] * 12.7),
             P_LWAVE=2 if r["LFO SAW"] else 3 if r["LFO SQ"] else 1,   # (N_LWAVE: 1 TRI, 2 SAW, 3 SQUARE)
             P_FM3_SUS=48 | (1 if r["LFO SAW"] else 0) | (2 if r["LFO TRI"] else 0) | (4 if r["LFO SQ"] else 0)
             | (8 if r["WM>PW B"] and not r["WM>PW A"] else 0),   # (the three SHAPE switches, summed; the wheel's PW on B alone)
             P_LRATE=lfo(r["LFO FREQ"]),
             # WHEEL-MOD: the LFO reaches its destinations by the wheel (voice.c); these, with the wheel all the way
             P_LD_SHP=40, P_LD_PIT=6, P_LD_FLT=30,
             P_FM4_LEVEL=(1 if r["WM>FREQ A"] or r["WM>FREQ B"] else 0) | (2 if r["WM>PW A"] or r["WM>PW B"] else 0)
             | (4 if r["WM>FILT"] else 0),
             P_VOICE=3 if r["UNISON"] else 0, P_GLIDE=cl(r["GLIDE"] * 8),
             P_TRANS=cl(base - 12, -24, 24), P_LEVEL=lv)
    out.append((n, [v[i] for i in IDS]))
print("/* SPDX-License-Identifier: GPL-3.0-only */")
print("/* J-PRO: the original's factory programs as its panel had them (tools/yei_p5_presets.py; do not edit) */")
print("#define P5_N %du" % len(out))
print("static const uint8_t P5_ID[] = {%s};" % ", ".join(IDS))
print("#define P5_PRESETS \\")
for n, _ in out:
    print('    {"%s", {0, 0, 7, 60, 0, 0, 70, 16}, {0, 64, 127, 20}, 0, 0, FX(0, 0, 0, 0)}, \\' % n)
print("")
# the knobs' laws, for the panel to show a value as the original's knob had it: the value at 0.0, 0.1 .. 10.0
for nm, f in (("ATK", atk), ("REL", rel), ("LFO", lfo), ("CUT", lambda k: cl(cut(k), -28, 127))):
    print("static const int8_t P5_T_%s[101] = {%s};" % (nm, ", ".join(str(f(k / 10)) for k in range(101))))
print("static const uint8_t P5_FQ[11][2] = {%s};   /* FREQUENCY: tenths of the knob, semitones */" % ", ".join("{%d, %d}" % (round(k * 10), s) for k, s in FQ))
print("static const int8_t P5_V[P5_N][sizeof P5_ID] = {")
for n, v in out:
    print("    {%s},   /* %s */" % (", ".join(str(x) for x in v), n))
print("};")
