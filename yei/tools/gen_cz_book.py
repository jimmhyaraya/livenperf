#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
"""LIVEnPERF Yei Edition: J-CZ1's sounds of the instrument itself -> firmware/src/yei_cz_book.h (committed: the firmware
build needs no step for it; run this again after editing the values below).

    python3 tools/gen_cz_book.py            write the header
    python3 tools/gen_cz_book.py --check    1 if the header is not what this file gives

Forty tones for a CZ-101 as its panel shows them (JJ chose them by ear), after the 24 written for the Yei Edition, whose
numbers stay. A tone: LINE SELECT (1 one line, 2 the other, 3 1+2', 4 1+1'), RING, NOISE | DETUNE sign, OCT, NOTE, FINE |
VIBRATO wave, DELAY, RATE, DEPTH | OCTAVE | line 1 | line 2 (none: it does not sound). A line: FIRST SECOND; DCO's steps;
DCW's KEY FOLLOW; DCW's steps; DCA's KEY FOLLOW; DCA's steps. Steps: RATE/LEVEL .. up to END, sN: the SUSTAIN one.
LEVELS: the track's LEVEL of each (tools/yei_levels.py writes it): one loudness for all.
"""
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / "firmware" / "src" / "yei_cz_book.h"
LEVELS = [
    67, 69, 72, 62, 71, 78, 68, 69, 63, 61, 71, 67, 87, 77, 72, 85, 73, 73, 81, 63,
    65, 71, 62, 76, 76, 61, 68, 75, 74, 70, 88, 71, 64, 75, 78, 83, 70, 74, 59, 72,
]
TONES = [
    ("SynBrass 1", "3 0 0|+ 0 0 7|1 60 50 8|0|3 0;50/0;0;63/81 27/65 18/50 49/64 77/50 43/0 s5;0;83/99 36/0 s1|5 0;99/60 68/0;2;76/99 55/96 33/57 39/0 s3;2;71/99 32/91 50/59 32/0 s2"),
    ("SynBrass 2", "4 0 0|+ 0 0 7|1 0 50 0|-1|3 0;99/33 68/0;3;66/78 47/88 47/24 58/0 s3;9;82/99 36/91 79/59 34/0 s2|"),
    ("SynBrass 3", "4 1 0|+ 0 0 5|1 0 50 0|-1|5 0;73/33 68/0;0;75/98 46/72 37/73 26/0 s3;9;82/99 87/98 80/79 55/0 s2|"),
    ("Strings 1", "4 0 0|+ 0 0 7|1 11 51 18|0|1 0;50/0;2;99/99 40/0 s1;2;72/99 38/0 s1|"),
    ("Strings 2", "4 0 0|+ 0 0 12|1 11 51 18|0|1 0;50/0;7;99/95 40/0 s1;9;60/99 30/93 31/0 s2|"),
    ("SynStrings", "4 0 0|+ 0 0 10|1 7 53 18|1|1 4;50/0;0;99/99 83/96 37/83 41/0 s3;0;93/87 39/0 s1|"),
    ("Soft Organ", "3 0 0|+ 3 0 0|1 0 50 0|-1|2 0;50/0;8;99/67 0/0 s1;0;83/99 59/0 s1|2 0;50/0;4;99/67 0/0 s1;0;84/56 59/0 s1"),
    ("E.Organ 1", "3 0 0|+ 2 0 0|1 0 61 26|0|3 4;99/57 99/0;9;99/53 73/0 0/23 50/0 s3;9;99/99 99/0 s1|3 4;99/57 99/0;9;99/53 73/0 0/23 50/0 s3;9;99/84 99/0 s1"),
    ("E.Organ 2", "3 0 0|+ 0 0 8|1 0 50 0|0|3 4;99/66 99/0;9;12/19 70/0 0/23 50/0 s3;9;99/99 65/0 s1|3 4;99/57 99/0;9;99/53 73/0 0/23 50/0 s3;9;99/99 65/0 s1"),
    ("Pipe Organ", "3 0 0|+ 2 0 0|1 1 10 4|-1|1 2;50/0;5;99/78 50/0 s1;0;75/99 45/75 25/0 s1|2 8;50/0;5;99/25 0/0 s1;0;75/99 59/75 34/0 s1"),
    ("Synth Organ", "4 0 0|+ 0 0 7|1 0 50 0|0|2 8;99/73 95/0;0;99/90 99/20 10/15 10/20 10/15 10/20 10/15 1/0 s7;0;99/99 65/90 70/65 30/0 65/0 s2|"),
    ("Piano", "4 0 0|+ 0 0 1|1 0 50 0|0|3 5;50/0;8;99/70 20/44 37/0 s2;3;90/99 30/80 25/2 50/0 s3|"),
    ("FantaPiano 1", "3 0 0|+ 2 11 0|1 0 50 0|1|1 0;50/0;0;99/0;1;99/84 73/43 49/67 49/24 49/61 39/0 50/0 s1|1 0;50/0;0;99/27 50/0;4;99/90 45/0"),
    ("FantaPiano 2", "3 1 0|+ 3 0 0|1 0 50 0|0|5 0;50/0;9;99/14 12/0;0;98/99 30/0|4 0;50/0;9;99/44 12/0;0;99/63 49/0"),
    ("Harpsichord", "4 0 0|- 1 0 0|1 0 50 0|1|3 0;50/0;2;96/96 17/0 s1;1;84/99 35/0 46/0 s2|"),
    ("Funky Clavi", "3 0 0|+ 1 0 6|1 0 50 0|0|3 7;99/66 99/0;0;99/50 0/0 s1;0;99/90 33/16 57/0 99/0 s3|3 7;50/0;0;99/50 0/0 s1;0;76/1 94/99 58/90 44/0 90/0 s4"),
    ("SynClavi 1", "3 1 0|+ 2 2 0|1 0 23 2|0|3 4;50/0;9;99/0;4;95/99 26/0 50/0 s2|2 0;50/0;9;99/86 25/0;0;95/99 23/0"),
    ("SynClavi 2", "3 1 0|+ 3 0 11|1 0 23 2|0|3 4;50/0;1;99/24 0/0;6;95/99 26/0 45/0 s2|1 0;50/0;4;99/89 42/0;5;95/99 23/0"),
    ("Bell-Lyra", "3 1 0|+ 1 8 27|1 0 50 0|1|1 0;99/80 99/0;0;99/0;0;99/99 48/0|5 0;99/99 99/0;0;99/75 99/0;0;99/99 54/0 s1"),
    ("Trumpet", "3 0 0|+ 0 0 0|1 53 52 9|0|3 0;50/0;4;73/99 53/88 50/0 s2;1;83/99 55/0 s1|3 0;50/0;0;75/99 53/88 50/0 s2;0;83/99 55/0 s1"),
    ("Saxophone", "4 0 0|+ 0 0 0|1 50 60 11|0|3 4;99/29 64/0 50/0 s2;9;74/93 50/0 s1;1;73/93 64/0 s1|"),
    ("Blues Harp", "3 0 0|+ 0 0 2|2 50 58 4|-1|1 5;97/72 45/0 s1;0;98/28 24/0;0;75/99 24/0 70/0|1 5;97/72 45/66 0/0 s1;0;99/99 24/0 87/0;0;75/87 24/0 70/0"),
    ("Cello", "1 0 0|+ 0 0 0|1 50 53 12|0|1 4;50/0;0;83/99 59/66 31/48 85/0 50/0 s2;2;62/68 34/99 25/70 50/0 s3|"),
    ("Wood Bass", "3 1 0|- 1 0 0|1 31 50 29|-1|1 0;50/0;0;92/80 44/62 47/0;3;99/99 33/0 42/0|1 0;0/2 0/0;0;92/80 44/0;3;99/99 33/0 86/0"),
    ("Guitar", "4 1 0|+ 1 7 1|1 69 54 5|0|1 0;99/74 85/0;3;95/99 99/25 99/50 28/0;2;90/99 25/0 72/0|"),
    ("E.Guitar", "4 0 0|+ 0 0 0|1 65 52 15|0|3 4;93/66 93/0 93/66 93/0 93/66 93/0 93/66 93/0;6;99/70 82/99 99/70 82/99 99/85 23/0 50/0;4;99/62 95/99 99/82 80/99 20/75 58/51 65/0 s5|"),
    ("E.Bass", "4 1 0|+ 0 7 4|1 33 55 23|0|2 3;50/0;7;97/99 43/79 50/74 52/0 s3;0;99/99 21/0 61/0 s2|"),
    ("SynBass 1", "4 1 0|+ 1 7 5|1 33 23 6|-1|3 4;50/0;9;97/99 47/84 53/0 50/0 s3;9;99/99 19/0 56/0 s2|"),
    ("SynBass 2", "4 0 0|+ 0 0 0|1 54 50 20|-1|3 4;99/64 55/0;9;91/81 62/78 45/24 58/0 s3;9;99/99 36/0 52/0 s2|"),
    ("Sitar", "4 0 0|+ 1 0 7|1 0 3 4|1|3 8;3/1 45/20 40/0;2;99/99 97/30 35/99 13/0;2;99/99 30/80 20/0|"),
    ("Synth Koto", "4 1 0|+ 1 0 5|1 45 50 7|1|1 4;50/0;9;99/61 50/0;3;99/99 80/90 35/0|"),
    ("Voice 1", "3 0 0|+ 1 0 10|1 24 54 20|-1|1 0;99/65 40/66 0/0 s2;0;99/0;0;59/99 21/74 31/75 60/0 s2|1 0;50/0;4;46/65 35/20 54/0 s2;0;67/90 21/77 12/90 35/0 s3"),
    ("Voice 2", "3 0 0|+ 0 0 2|1 50 55 25|-1|8 0;0/2 0/0 0/2 0/0 0/2 0/0 0/2 0/0;9;99/32 0/0 s1;0;75/99 80/0 50/0 s1|7 0;50/0;9;99/38 0/0 s1;0;75/99 80/0 50/0 s1"),
    ("Music Box", "3 0 0|+ 3 10 3|1 51 52 5|1|1 0;99/66 0/0 s1;0;99/0;5;94/99 21/0 37/0 s2|1 0;50/0;4;99/76 24/0 s1;3;99/74 56/28 38/0 46/0 s3"),
    ("Glass", "3 1 0|+ 2 2 45|1 35 50 11|1|2 0;50/0;1;99/12 12/0;4;95/99 36/0|2 0;50/0;1;98/65 38/0;2;99/99 50/0"),
    ("Steel Drum", "4 1 0|+ 2 3 8|1 0 38 15|0|5 0;99/62 76/0;0;99/83 51/0;2;99/99 52/0|"),
    ("Synth Harp", "3 1 0|+ 0 0 5|1 51 52 5|-1|5 0;50/0;0;99/99 50/30 0/99 50/0 s3;0;90/99 30/0 s1|4 0;50/0;0;99/99 82/85 46/60 50/0 0/0 s4;0;99/99 89/70 50/80 50/0 s3"),
    ("GlassHarmon", "4 0 0|+ 2 0 0|1 0 50 0|1|1 0;50/0;0;99/0;0;51/95 32/57 36/0 s2|"),
    ("Fantasy", "1 0 0|+ 0 0 0|1 71 40 39|0|1 0;64/64 64/65 64/66 0/0 s3;9;20/46 28/0 0/0;0;84/99 38/34 70/76 44/38 73/83 47/38 73/87 29/0 s1|"),
    ("70s Synth", "4 0 0|- 1 0 0|1 0 50 0|0|1 6;50/0;0;35/62 29/41 24/30 26/0 s3;0;70/99 28/91 79/59 40/0 s2|"),
]


def num(s):
    return [int(x) for x in s.split()]


def env(s):
    """steps -> [END | SUSTAIN << 4, RATE, LEVEL ..]"""
    f, sus, b = s.split(), 0, []
    if f[-1][0] == "s":
        sus = int(f.pop()[1:])
    for x in f:
        r, l = (int(v) for v in x.split("/"))
        assert 0 <= r <= 99 and 0 <= l <= 99, s
        b += [r, l]
    assert 1 <= len(f) <= 8 and sus < len(f) + 1, s
    return [len(f) | sus << 4] + b


def pack(tone):
    """the bytes eng_phase.c cz_book_load reads"""
    sel, det, vib, octv, one, two = tone.split("|")
    (a, ring, noise), v = num(sel), num(vib)
    d = [int(x) for x in det[1:].split()]
    b = [a - 1 | (1 if ring else 2 if noise else 0) << 2 | (det[0] == "-") << 4 | (int(octv) + 1) << 5 | bool(two) << 7,
         d[0] << 4 | d[1], d[2], v[0], v[1], v[2], v[3]]
    assert 0 <= d[0] <= 3 and 0 <= d[1] <= 11 and 0 <= d[2] <= 60 and 1 <= v[0] <= 4
    for ln in [one] + ([two] if two else []):
        f = ln.split(";")
        w = num(f[0])
        b += [w[0] << 4 | w[1], int(f[2]) << 4 | int(f[4])] + env(f[1]) + env(f[3]) + env(f[5])
    return b


def text():
    assert len(TONES) == len(LEVELS) == 40 and all(len(n) <= 12 for n, _ in TONES)
    o = ["/* SPDX-License-Identifier: GPL-3.0-only", " * generated by tools/gen_cz_book.py: do not edit */",
         "/* PHASE_PRESETS' (eng_phase.c): no ADSR of its own, no effect: the instrument had none */", "#define CZ_BOOK_PRESETS \\"]
    o += ['    {"%s", {0, 0, 0, 0, 0, 0, 0, 0}, {10, 70, 90, 60}, 0, 0, FX(0, 0, 0, 0)}, \\' % n for n, _ in TONES]
    o += ["", "static const uint8_t CZ_BOOK_LV[%d] = {%s};" % (len(LEVELS), ", ".join(map(str, LEVELS)))]
    at, body = [], []
    n = 0
    for name, t in TONES:
        b = pack(t)
        at.append(n)
        n += len(b)
        body.append("    %s, /* %s */" % (", ".join(map(str, b)), name))
    o += ["static const uint16_t CZ_BOOK_AT[%d] = {%s};" % (len(at), ", ".join(map(str, at))),
          "static const uint8_t CZ_BOOK[%d] = {" % n] + body + ["};", ""]
    return "\n".join(o)


if __name__ == "__main__":
    t = text()
    if "--check" in sys.argv:
        sys.exit(0 if OUT.exists() and OUT.read_text(encoding="utf-8") == t else "gen_cz_book: yei_cz_book.h is not up to date")
    OUT.write_text(t, encoding="utf-8")
    print("gen_cz_book: %s" % OUT)
