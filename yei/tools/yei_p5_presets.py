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
       "P_LD_FLT", "P_FM4_LEVEL", "P_FM3_SUS", "P_FM4_SUS", "P_VOICE", "P_PRIO", "P_DETUNE", "P_GLIDE", "P_TRANS", "P_LEVEL", "P_FM1_LEVEL"]
cl = lambda v, a=0, b=127: int(max(a, min(b, round(v))))
# The original's time knobs: 3.2 times a mark (its service manual: 24.3K and 0.039 uF; "about 1 s" at 6, "more than
# 20 s" at 10). Measured on the original's own programs, a note at a time, in two recordings (a rev. 2 and a rev. 3):
#   ATTACK, 10 to 90 %: 0.03 s at 4, 0.075 at 5, 0.24 at 5.8, 0.4 at 6: 0.28 ms x 3.2^k
#   DECAY, RELEASE, their tau: the filter's at 5.6 0.10 s (Brass), the volume's at 7.5 0.9 s (the electric pianos), a
#   RELEASE of 5.3 0.055 s: 0.145 ms x 3.2^k. (A RELEASE past 6: not measured, the takes are cut.)
# (Until 0.7's first test builds: one point, 5.8 = 0.6 s, read off a phrase with chords: three to six times too long.)
# Past 7.5 the times grow less, twice a mark (measured on the rev. 2's long releases, a note at a time: Descending
# Bells, RELEASE 8.7, 10 dB down in 1.4 s and 20 in 2.2; Unison Glide and Fourths, RELEASE 8, 10 dB in 0.7 and 1.4 s:
# 3.2 a mark gave two to three times that; three programs, not a calibration: an estimate, to be heard)
TAU = lambda k: 0.000145 * 3.2 ** min(k, 7.5) * 2.0 ** max(k - 7.5, 0)
# ATTACK: ours is a straight line, its whole time 0.13 s at 64 and twice that every 8 (measured, 48 .. 127): the
# original's 10 to 90 % is 0.8 of it
atk = lambda k: 0 if k < 0.3 else cl(64 + 8 * math.log2(0.00028 * 3.2 ** k / 0.8 / 0.13))
# the filter envelope's ATTACK is its own, a curve as the original's (je_pro.c pro_fenv: towards 1.3, 0.42 s to the
# top at 88 and twice that every 9.87); the original's whole attack: 1.33 of its 10 to 90 %
fatk = lambda k: 0 if k < 0.3 else cl(88.3 + 9.87 * math.log2(1.33 * 0.00028 * 3.2 ** k / 0.418), 1)
# DECAY, RELEASE: these programs' own, longer law (eng_polymod.c yei_pro_k: 165 steps of the tables' in 127): 20 dB
# down in 0.215 s at 68, twice that every 7.6 (measured, 60 .. 116); the original's, 2.3 tau
rel = lambda k: 0 if k < 0.3 else cl(68 + 7.6 * math.log2(2.303 * TAU(k) / 0.215))
# CUTOFF: an octave a mark (the manual: ten octaves). With KEYBOARD the original's filter follows the key, not the
# oscillators' FREQUENCY: at 0 it stands at 0.16 of the pitch a key sounds with A at 2.4 (measured on the harmonics of
# single notes: Low Strings, CUTOFF 5.6 and no envelope, 9.4 times the note; Brass held, CUTOFF 0, ENV AMT 7, SUSTAIN 5,
# 2.45 times, and 32 times and more at its peak: ENV AMT 1.12 octaves a mark, eng_polymod.c PRO_FENV). Ours: 16 times
# the note at 100, 14.02 steps an octave, the key as TRANS moves it (tr: semitones). Without KEYBOARD: 8.2 Hz at 0
# (the manual), ours as at C4. (Until 0.7's first test builds: two octaves more open, the envelope less than half.)
cut = lambda k, tr=0: 7.1 + 14.02 * k - 14.02 * tr / 12
cut_off = lambda k: 14.02 * k - 26
# PULSE WIDTH: the original's pulse is 10 % wide at 1.4, 26 .. 31 % at 3 and 90 % at 8 (measured on the harmonics of
# single notes: Muted Clav, the two Strings and Organ With Resonance, Release-Repeat): 12 % a mark, a square at 4.7.
# Ours: +-64 around the square, 128 the whole. (Until 0.7's first test builds: 8.2 % a mark around 5.)
pw = lambda k: (0.12 * k - 0.56) * 128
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
    if n == "Muted Clav":       # (the one value not the sheet's drawing's, Jim's yes: its AMPLIFIER has DECAY 0 and
        r["V D"] = 7.5          # SUSTAIN 0, a click, and its own text a sound that dies slowly; the rev. 2's falls
                                # 10 dB in 0.8 s; JJ, by ear on the keyboard, set 7.7)
    # (0.7.6, 24-Dec) three more, chosen by ear on the listening page against the rev. 2 of the video, the sheet's value
    # and the one fitted to the video side by side (Jim's answers): the rev. 2's sweep of the slave is longer and
    # shallower than the sheets' numbers give with our laws, and its organ's filter lower. No law was found that fits
    # these and leaves Brass and Octave Sawteeth where they match (measured: medir-contra-original), so they are values
    if n == "Sync I":
        r["PM FILT ENV"], r["F D"], r["CUTOFF"] = 3.9, 7.0, 6.5   # (the sheet: 6.2, 6.0 and 5.5)
    if n == "Sync II":
        r["PM FILT ENV"], r["F D"] = 3.6, 7.8           # (the sheet: 7.0 and 7.0)
    if n == "Organ Res":
        r["CUTOFF"] = 2.4                               # (the sheet: 3.4; 0.7.6 had 2.1)
    # (0.7.7, 24-Dec) six more the same way, a second page (Jim's and JJ's answers; Flutes and Echo Repeat on JJ's,
    # whose ear leads on likeness), CUTOFF alone, measured by half octaves inside each note against the rev. 2
    # (the sheet: 2.4, 3.0, 3.3, 5.4, 2.6 and 3.0)
    P2 = {"Elec Piano": 0.9, "Noise Sweep": 4.3, "Slow Sync": 4.3, "Muted Clav": 4.7, "Flutes": 2.1, "Echo Repeat": 2.0}
    if n in P2:
        r["CUTOFF"] = P2[n]
    # (0.7.7) a second round by ear (Jim's answers): the rev. 2's electric piano shows no sweep of the filter, and its
    # noise sweep reaches higher (the sheet: FILTER ENV AMT 3.0; CUTOFF 3.0 and POLY-MOD OSC B 6.8)
    if n == "Elec Piano":
        r["F ENV AMT"], r["CUTOFF"] = 0.0, 3.4
    if n == "Noise Sweep":
        r["CUTOFF"], r["PM OSC B"] = 5.8, 10.0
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
    # (P_FM4_DEC's bit 6: B's KEYBOARD switch, je_pro.c: set = on in LO FREQ, off out of it)
    v = dict(P_E0=(1 if r["A PLS"] and not r["A SAW"] else 0) + (2 if r["SYNC"] else 0),
             P_E1=3 if r["LO FREQ"] else (bw[0] if bw else 0),
             P_E2=cl(r["B FREQ"] * 3.6, 0, 36) if low else cl(b - base, 0, 36), P_E3=cl(r["MIX B"] * 12.7),
             P_E4=cl(r["PM FILT ENV"] * 12.7), P_E5=0,
             P_E6=cl(cut(r["CUTOFF"], cl(base - 12, -24, 24)) if r["F KBD"] else cut_off(r["CUTOFF"])), P_E7=cl(r["RES"] * 12.7),
             P_ATK=atk(r["V A"]), P_DEC=rel(r["V D"]), P_SUS=cl(r["V S"] * 12.7), P_REL=rel(r["V R"]),
             P_ED_FLT=cl(r["F ENV AMT"] * 6.3, 0, 63),
             P_FM1_ATK=fatk(r["F A"]), P_FM1_DEC=rel(r["F D"]), P_FM1_SUS=cl(r["F S"] * 12.7), P_FM1_REL=rel(r["F R"]),
             P_FM2_DEC=2 if r["F KBD"] else 1, P_FM2_SUS=cl(r["MIX A"] * 12.7), P_FM2_REL=cl(r["NOISE"] * 12.7),
             P_ED_FX=cl(pw(r["A PW"]), -64, 63), P_FM3_DEC=cl(64 + pw(r["B PW"]), 1, 127), P_FM3_ATK=more,
             P_FM4_REL=cl(r["B FINE"] * 12.7), P_FM4_DEC=cl(a - base, 0, 48) | (64 if bool(r["B KBD"]) == bool(r["LO FREQ"]) else 0), P_FM3_REL=pmd,
             P_FM4_ATK=cl(r["PM OSC B"] * 12.7),
             P_LWAVE=2 if r["LFO SAW"] else 3 if r["LFO SQ"] else 1,   # (N_LWAVE: 1 TRI, 2 SAW, 3 SQUARE)
             P_FM3_SUS=48 | (1 if r["LFO SAW"] else 0) | (2 if r["LFO TRI"] else 0) | (4 if r["LFO SQ"] else 0)
             | (8 if r["WM>PW B"] and not r["WM>PW A"] else 0),   # (the three SHAPE switches, summed; the wheel's PW on B alone)
             P_LRATE=lfo(r["LFO FREQ"]),
             # WHEEL-MOD: the LFO reaches its destinations by the wheel (voice.c); these, with the wheel all the way
             P_LD_SHP=40, P_LD_PIT=6, P_LD_FLT=30,
             P_FM4_LEVEL=(1 if r["WM>FREQ A"] or r["WM>FREQ B"] else 0) | (2 if r["WM>PW A"] or r["WM>PW B"] else 0)
             | (4 if r["WM>FILT"] else 0),
             P_FM4_SUS=cl(r["WM MIX"] * 10, 0, 100) if r["WM MIX"] else 127,   # SOURCE MIX: this much noise in the wheel's modulation
             P_VOICE=3 if r["UNISON"] else 0,
             # UNISON as the original's (its manual, 2-7 and 2-8): the lowest key plays, every voice tuned the same. Ours
             # are exactly in tune where its five drifted a little: DETUNE 6 (about 2 cents each side; an estimate)
             P_PRIO=1, P_DETUNE=6, P_GLIDE=cl(r["GLIDE"] * 8),
             P_TRANS=cl(base - 12, -24, 24), P_LEVEL=lv,
             # CUTOFF past the value's 127 (the sheet's 8.6 with KEYBOARD and up): the rest, PRO_CUTP (eng_polymod.c)
             P_FM1_LEVEL=cl(cut(r["CUTOFF"], cl(base - 12, -24, 24)) - 127, 0, 40) if r["F KBD"] else 0)
    if n == "Delayed Harm":     # (0.7.7, chosen by ear on the third page, Jim: "the delay and the video's values") the rev. 2
        # of the video has A 39 semitones over B (its sheet's text: 36), B a triangle alone (the sheet's drawing read
        # as all three), A's pulse narrower and the top a little more open: measured by bands against its chords
        v["P_FM4_DEC"] = (v["P_FM4_DEC"] & 64) | 39
        v["P_E1"], v["P_FM3_ATK"] = 1, (v["P_FM3_ATK"] & ~14) | 4
        v["P_ED_FX"], v["P_E6"] = 38, v["P_E6"] + 3     # (PW A 5.1 and CUTOFF 5.9 on the sheet)
    if n == "Random Arp":       # (0.7.9, chosen by ear, JJ: "the corrected rate and the pulse the other way round") B's pulse
        # as the sheet has it shuts the filter most of its cycle; the video's note is open ~83 % of it: the other side
        v["P_FM3_DEC"] = 128 - v["P_FM3_DEC"]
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
# (0.7.4) F-ATTACK's knob goes on past the value's 127 (the original's 8.4) to its 10, 154: the same law, which is
# measured up to 6 only; past it, the manual's 3.2 a mark: an estimate, ~42 s at 10 (eng_polymod.c PRO_FATKK)
fatk_t = lambda k: 0 if k < 0.3 else cl(88.3 + 9.87 * math.log2(1.33 * 0.00028 * 3.2 ** k / 0.418), 1, 154)
for nm, f in (("ATK", atk), ("FATK", fatk_t), ("REL", rel), ("LFO", lfo), ("CUT", lambda k: cl(cut(k), -28, 127))):
    print("static const %s P5_T_%s[101] = {%s};" % ("int16_t" if nm == "FATK" else "int8_t", nm, ", ".join(str(f(k / 10)) for k in range(101))))
print("static const uint8_t P5_FQ[11][2] = {%s};   /* FREQUENCY: tenths of the knob, semitones */" % ", ".join("{%d, %d}" % (round(k * 10), s) for k, s in FQ))
print("static const int8_t P5_V[P5_N][sizeof P5_ID] = {")
for n, v in out:
    print("    {%s},   /* %s */" % (", ".join(str(x) for x in v), n))
print("};")
