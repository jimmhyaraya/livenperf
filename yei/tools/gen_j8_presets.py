#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Stephane Schmitz (Mini-Ju08, firmware/src/ju_presets.h: the 64 patches this converts)
# Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition: the conversion)
"""J-8 (firmware/src/eng_ju8.c): its 64 factory presets, converted from the patches of Mini-Ju08
(https://github.com/eldontyrellcorp/Mini-Ju08, GPL-3.0-only, by Stephane Schmitz: firmware/src/ju_presets.h, his own
patches, generated there from jupiter8_esp32/src/dsp/presets.cpp).

    python3 tools/gen_j8_presets.py PATH/TO/Mini-Ju08/firmware/src/ju_presets.h [firmware/src/ju8_presets.h]

His parameters run 0..255, the Yei's 0..127: the same curves (eng_ju8.c), so a value v becomes round(v 127 / 255).
What changes its form:
  the two RANGEs       VCO-1's is the track's RANGE (P_TRANS, octaves), VCO-2's the interval TUN2 against VCO-1
                       (LOW FREQ: its rate, 12 RANGE - 24)
  VCO-2 TUNE           FINE in cents, (v - 128) 50 / 127
  the envelope times   Felucca's tables, 1 ms .. 10 s: decay and release the same law as his (v 127 / 255); the attack
                       (his 1 ms .. 5 s) at 0.92474 of it
  LFO DELAY            his 4 x^2 s as Felucca's FADE (the index of that time)
  LFO WAVE             SINE SAW SQUARE RANDOM -> SIN SAW SQR S&H
  VCA LFO              0..3 (0, 30, 60, 100 %) -> LFO > AMP 0 38 76 127
  VCA LEVEL            not converted: each preset's LEVEL is measured against J-106's median loudness (LEVELS below,
                       tests/yei_j8_test.c with LEVELS=1 prints them)
  ASSIGN               SOLO -> MONO, UNISON -> UNISON (DETUNE 16), POLY 1 -> POLY
  the effects          his chorus / delay / reverb switches and sends -> the Yei's sends (chorus on: 48, the delay's
                       send / 2, the reverb's send as it is; the overdrive of one patch: DRIVE 40); his other effect
                       types have no counterpart and are left out
  the names            upper case first, no trademark (JUPITER PAD -> Grand Pad)
Not converted: the envelopes' key follow and POLY 2 (no patch uses them), the bender section, his arpeggiator."""
import math, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = ("LFO_RATE LFO_DELAY LFO_WAVE VM_LFO VM_ENV VM_DEST VM_PW VM_PWMODE V1_XMOD V1_RANGE V1_WAVE V2_SYNC V2_RANGE "
         "V2_LOW V2_TUNE V2_WAVE MIX HPF VCF_CUT VCF_RES VCF_SLOPE VCF_ENV VCF_ENVSEL VCF_LFO VCF_KEY VCA_LEVEL VCA_LFO "
         "E1_A E1_D E1_S E1_R E1_KEY E1_POL E2_A E2_D E2_S E2_R E2_KEY ASSIGN").split()
RENAME = {"JUPITER PAD": "Grand Pad", "PWM PAD": "PWM Pad", "80S STRINGS": "80s Strings", "E-PIANO": "E-Piano"}
# each preset's LEVEL (112 = 0 dB, 0.5 dB a step): measured, tests/yei_j8_test.c LEVELS=1
LEVELS = [
    112, 111, 99, 103, 112, 122, 106, 111,
    106, 96, 121, 108, 93, 124, 112, 102,
    104, 102, 101, 101, 106, 114, 97, 103,
    108, 112, 98, 111, 104, 108, 103, 105,
    108, 107, 95, 106, 111, 110, 110, 112,
    105, 113, 97, 108, 107, 111, 103, 98,
    101, 100, 99, 114, 109, 105, 110, 112,
    92, 124, 121, 99, 97, 103, 99, 119,
]
V_POLY, V_MONO, V_UNISON = 0, 1, 3


def sc(v):
    return int(round(v * 127 / 255.0))


def title(s):
    if s in RENAME:
        return RENAME[s]
    return " ".join(w[0] + w[1:].lower() for w in s.split())


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    src = open(sys.argv[1], encoding="utf-8").read()
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "..", "firmware", "src", "ju8_presets.h")
    pat = re.compile(r'\{"([^"]+)", \{([0-9,]+)\}, \{(\d+),(\d+),(\d+),(\d+), \{([-0-9,]+)\}, \{([-0-9,]+)\}, \{([-0-9,]+)\}\}\}')
    P = []
    for m in pat.finditer(src):
        v = dict(zip(NAMES, (int(x) for x in m.group(2).split(","))))
        fx = [int(m.group(i)) for i in range(3, 7)]
        d = [int(x) for x in m.group(8).split(",")]
        r = [int(x) for x in m.group(9).split(",")]
        P.append((m.group(1), v, fx, d, r))
    if len(P) != 64 or len(LEVELS) != 64:
        sys.exit("gen_j8_presets: %d patches read (64 expected)" % len(P))
    pre, ext, seen = [], [], set()
    for i, (name, v, (mtype, mon, don, ron), d, r) in enumerate(P):
        nm = title(name)
        if len(nm) > 12 or nm in seen or "jupiter" in nm.lower():
            sys.exit("gen_j8_presets: name %r" % nm)
        seen.add(nm)
        low = v["V2_LOW"] != 0
        tun2 = 12 * v["V2_RANGE"] - 24 if low else 12 * (v["V2_RANGE"] - v["V1_RANGE"])
        if not -24 <= tun2 <= 24:
            sys.exit("gen_j8_presets: %s: VCO-2 %d semitones from VCO-1" % (nm, tun2))
        fine = int(round((v["V2_TUNE"] - 128) * 50 / 127.0))
        e = [v["V1_WAVE"] & 3, v["V2_WAVE"] & 3, tun2, fine, sc(v["VCF_CUT"]), sc(v["VCF_RES"]), sc(v["MIX"]),
             sc(v["V1_XMOD"])]
        atk = lambda a: int(round(127 * (a / 255.0) * 0.92474))
        env2 = [atk(v["E2_A"]), sc(v["E2_D"]), sc(v["E2_S"]), sc(v["E2_R"])]
        env1 = [atk(v["E1_A"]), sc(v["E1_D"]), sc(v["E1_S"]), sc(v["E1_R"])]
        mono = 1 if v["ASSIGN"] == 0 else 0
        voice = {0: V_MONO, 1: V_UNISON}.get(v["ASSIGN"], V_POLY)
        dist = 40 if mon and mtype == 7 else 0
        chor = 48 if mon and mtype <= 2 else 0
        dly = int(round(d[0] / 2.0)) if don else 0
        rev = r[0] if ron else 0
        ms = 4000.0 * (v["LFO_DELAY"] / 255.0) ** 2
        lfade = 0 if ms < 1.5 else max(1, min(127, int(round(127 * math.log(ms) / math.log(1e4)))))
        x = dict(
            e1=env1, fkey=sc(v["VCF_KEY"]), vlfo=sc(v["VM_LFO"]), venv=sc(v["VM_ENV"]), pwmd=v["VM_PWMODE"] % 3,
            pw=sc(v["VM_PW"]), slope=127 if v["VCF_SLOPE"] else 0, flfo=sc(v["VCF_LFO"]), fenv=sc(v["VCF_ENV"]),
            hpf=sc(v["HPF"]), dest={0: 1, 1: 0, 2: 2}[v["VM_DEST"]], v2md=2 if low else 1 if v["V2_SYNC"] else 0,
            fsel=(0 if v["VCF_ENVSEL"] else 1) | (2 if v["E1_POL"] else 0), lrate=sc(v["LFO_RATE"]), lfade=lfade,
            lwave=[0, 2, 3, 4][v["LFO_WAVE"] & 3], ldamp=[0, 38, 76, 127][v["VCA_LFO"] & 3], level=LEVELS[i],
            voice=voice, detune=16 if voice == V_UNISON else 40, trans=12 * (v["V1_RANGE"] - 1))
        pre.append('    {"%s", {%s}, {%s}, 0, %d, FX(%d, %d, %d, %d)},' % (
            nm, ", ".join(str(a) for a in e), ", ".join(str(a) for a in env2), mono, dist, chor, dly, rev))
        ext.append("    {{%s}, %s},   /* %s */" % (
            ", ".join(str(a) for a in x["e1"]),
            ", ".join(str(x[k]) for k in ("fkey vlfo venv pwmd pw slope flfo fenv hpf dest v2md fsel lrate lfade lwave "
                                          "ldamp level voice detune trans").split()), nm))
    L = ["/* SPDX-License-Identifier: GPL-3.0-only",
         " * Copyright (C) 2026 Stephane Schmitz (Mini-Ju08, firmware/src/ju_presets.h: the 64 patches)",
         " * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition: their conversion to J-8's parameters) */",
         "/* generated by tools/gen_j8_presets.py from Mini-Ju08's ju_presets.h: do not edit.",
         " * J-8's 64 factory presets (eng_ju8.c): 8 banks of 8 (basses, pads, strings, brass, keys, leads, bells, effects) */",
         "static const preset_t JU8_PRESETS[64] = {",
         "    /* name, {WAV1 WAV2 TUN2 FINE CUT RES MIX XMOD}, ENV-2 {A D S R}, -, mono, the sends */"]
    L += pre
    L += ["};",
          "/* the rest of each (ju8_x_t): ENV-1 {A D S R}, KEY, VCO LFO, VCO ENV, PW MODE, PW, SLOPE, VCF LFO, VCF ENV, HPF, DEST,",
          " * VCO-2 MODE, VCF's envelope, LFO RATE, DELAY, WAVE, LFO > AMP, LEVEL, VOICE, DETUNE, RANGE */",
          "static const ju8_x_t JU8_X[64] = {"]
    L += ext
    L += ["};", ""]
    open(out, "w", encoding="utf-8").write("\n".join(L))
    print("gen_j8_presets: %s (%d presets)" % (out, len(pre)))


if __name__ == "__main__":
    main()
