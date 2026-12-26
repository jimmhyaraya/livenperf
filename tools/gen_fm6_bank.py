#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 1.1 (Jim 2026-12-11): FM6's example bank, LIVEnPERF's own voices (no factory ROM data of any
instrument), for the empty B slots of the FM6 patch bank (the web editor writes them with FM6_PUT, a voice at a time,
only where a slot is empty). Written as operator settings with gen_fm6_patches.py's helpers; their loudness matched to
FM6's factory patches (F1..F8) through the unit's own render (tests/fm6_bank_level.c, the same phrases and loudness
as tools/level_presets.py) by the carriers' output levels.

  cc -O2 -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/fm6_bank_level.c -lm -o build/host/fm6_bank_level
  tools/gen_fm6_bank.py [--measure]

Writes docs/fm6/examples/livenperf-fm6.syx (a 32-voice bulk dump: these voices, then init voices) and
docs/fm6/examples/livenperf-fm6.txt (the list, each voice's level as measured). --measure runs the render (numpy,
scipy) and writes the carriers' level offsets into tools/fm6_bank_levels.txt; without it the offsets stored there are
used. Needs Python 3."""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gen_fm6_patches import INIT, PATCHES, op, pack, voice  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs/fm6/examples"
LEVELS = ROOT / "tools/fm6_bank_levels.txt"
TOOL = ROOT / "build/host/fm6_bank_level"
R_BASS, R_HELD, R_COMP, R_MELODY = 0, 1, 2, 3

# the carriers of each algorithm (OP numbers), the 6-operator layout's 32
CARRIERS = {1: (1, 3), 2: (1, 3), 3: (1, 4), 4: (1, 4), 5: (1, 3, 5), 6: (1, 3, 5), 7: (1, 3), 8: (1, 3), 9: (1, 3),
            10: (1, 4), 11: (1, 4), 12: (1, 3), 13: (1, 3), 14: (1, 3), 15: (1, 3), 16: (1,), 17: (1,), 18: (1,),
            19: (1, 4, 5), 20: (1, 2, 4), 21: (1, 2, 4, 5), 22: (1, 3, 4, 5), 23: (1, 2, 4, 5), 24: (1, 2, 3, 4, 5),
            25: (1, 2, 3, 4, 5), 26: (1, 2, 4), 27: (1, 2, 4), 28: (1, 3, 6), 29: (1, 2, 3, 5), 30: (1, 2, 3, 6),
            31: (1, 2, 3, 4, 5), 32: (1, 2, 3, 4, 5, 6)}

O = op
# (name, role, algorithm, OP1..OP6, voice settings). Names: 10 letters at most, no instrument or brand names.
BANK = [
    # keys
    ("BRIGHT EP", R_COMP, 5, [O(r=(96, 30, 25, 67), l=(99, 78, 0, 0), ol=96, kvs=2, rs=3),
                              O(r=(95, 45, 35, 78), l=(99, 72, 0, 0), ol=68, fc=1, kvs=6, rs=3),
                              O(r=(95, 22, 20, 50), l=(99, 92, 0, 0), ol=88, det=8, kvs=2, rs=2),
                              O(r=(97, 55, 40, 60), l=(99, 55, 0, 0), ol=76, fc=14, kvs=7, rs=3),
                              O(r=(95, 30, 20, 60), l=(99, 88, 0, 0), ol=76, det=6, kvs=1),
                              O(r=(95, 40, 30, 60), l=(99, 75, 0, 0), ol=60, fc=3, kvs=4)],
     dict(fb=4, lfs=34, lfd=33, lfw=4, lpms=2)),
    ("SOFT EP", R_COMP, 5, [O(r=(95, 22, 22, 62), l=(99, 80, 0, 0), ol=98, kvs=2, rs=2),
                            O(r=(95, 40, 35, 70), l=(99, 70, 0, 0), ol=52, kvs=5, rs=2),
                            O(r=(95, 18, 20, 50), l=(99, 92, 0, 0), ol=90, det=8, kvs=2, rs=2),
                            O(r=(96, 60, 40, 60), l=(99, 55, 0, 0), ol=55, fc=14, kvs=5, rs=3),
                            O(r=(95, 25, 20, 60), l=(99, 90, 0, 0), ol=72, det=6),
                            O(r=(95, 40, 30, 60), l=(99, 80, 0, 0), ol=40, kvs=3)],
     dict(fb=2, lfs=30, lfd=40, lamd=6, lfw=4, lpms=0)),
    ("HARD TINE", R_COMP, 5, [O(r=(99, 35, 25, 70), l=(99, 75, 0, 0), ol=94, kvs=3, rs=3),
                              O(r=(99, 60, 35, 78), l=(99, 60, 0, 0), ol=78, kvs=7, rs=4),
                              O(r=(99, 28, 20, 55), l=(99, 90, 0, 0), ol=86, det=9, kvs=3, rs=3),
                              O(r=(99, 70, 45, 62), l=(99, 45, 0, 0), ol=82, fc=14, kvs=7, rs=4),
                              O(r=(99, 35, 22, 60), l=(99, 85, 0, 0), ol=70, fc=2, kvs=2),
                              O(r=(99, 55, 35, 60), l=(99, 60, 0, 0), ol=66, fc=5, kvs=5)],
     dict(fb=5, lpms=0)),
    ("BELL KEYS", R_COMP, 5, [O(r=(99, 28, 24, 60), l=(99, 80, 0, 0), ol=96, kvs=2, rs=2),
                              O(r=(99, 50, 30, 60), l=(99, 60, 0, 0), ol=70, fc=1, kvs=4, rs=3),
                              O(r=(99, 35, 25, 55), l=(99, 80, 0, 0), ol=78, fc=4, det=8, rs=3),
                              O(r=(99, 60, 35, 60), l=(99, 50, 0, 0), ol=62, fc=4, kvs=4, rs=3),
                              O(r=(99, 30, 24, 60), l=(99, 85, 0, 0), ol=74, det=6),
                              O(r=(99, 45, 30, 60), l=(99, 70, 0, 0), ol=58, fc=7, kvs=3)],
     dict(fb=1, lpms=0)),
    ("PLUCK KEYS", R_COMP, 5, [O(r=(99, 32, 30, 60), l=(99, 78, 0, 0), ol=98, kvs=2, rs=3),
                               O(r=(99, 70, 40, 60), l=(99, 30, 0, 0), ol=82, fc=3, kvs=4, rs=3),
                               O(r=(99, 36, 30, 60), l=(99, 72, 0, 0), ol=92, fc=2, det=9, kvs=2, rs=3),
                               O(r=(99, 75, 45, 60), l=(99, 25, 0, 0), ol=78, fc=5, kvs=4, rs=3),
                               O(r=(99, 32, 30, 60), l=(99, 78, 0, 0), ol=90, det=5),
                               O(r=(99, 80, 45, 60), l=(99, 20, 0, 0), ol=74, fc=6, kvs=3)],
     dict(fb=6, lpms=0)),
    # mallets and bells
    ("VIBE BARS", R_COMP, 5, [O(r=(99, 35, 22, 45), l=(99, 70, 0, 0), ol=98, ams=2, kvs=2, rs=2),
                              O(r=(99, 70, 40, 50), l=(99, 0, 0, 0), ol=66, fc=4, kvs=5, rs=3),
                              O(r=(99, 38, 24, 45), l=(99, 70, 0, 0), ol=80, det=8, ams=2, rs=2),
                              O(r=(99, 80, 45, 50), l=(99, 0, 0, 0), ol=54, fc=10, kvs=4, rs=3),
                              O(ol=0), O(ol=0)],
     dict(fb=0, lfs=40, lamd=14, lfw=4, lpms=0)),
    ("TUBE BELLS", R_MELODY, 5, [O(r=(99, 25, 20, 30), l=(99, 80, 0, 0), ol=98, kvs=2, rs=1),
                                 O(r=(99, 30, 22, 35), l=(99, 75, 0, 0), ol=80, fc=3, ff=50, kvs=3),
                                 O(r=(99, 28, 22, 30), l=(99, 80, 0, 0), ol=86, fc=2, det=9, rs=1),
                                 O(r=(99, 32, 24, 35), l=(99, 70, 0, 0), ol=72, fc=7, kvs=3),
                                 O(r=(99, 22, 18, 30), l=(99, 85, 0, 0), ol=70, fc=1, det=5),
                                 O(r=(99, 30, 20, 35), l=(99, 70, 0, 0), ol=64, fc=3, ff=50)],
     dict(fb=0, lpms=0)),
    ("STEEL PANS", R_MELODY, 5, [O(r=(99, 40, 28, 50), l=(99, 85, 0, 0), ol=98, kvs=2, rs=2),
                                 O(r=(99, 55, 35, 55), l=(99, 40, 0, 0), ol=70, fc=2, kvs=4, rs=2),
                                 O(r=(99, 40, 28, 50), l=(99, 82, 0, 0), ol=94, fc=1, ff=1, det=9, rs=2),
                                 O(r=(99, 60, 35, 55), l=(99, 30, 0, 0), ol=66, fc=3, ff=5, kvs=4, rs=2),
                                 O(ol=0), O(ol=0)],
     dict(fb=0, pr=(99, 70, 99, 99), pl=(54, 50, 50, 50), lpms=0)),
    ("GLASS TINE", R_MELODY, 5, [O(r=(99, 30, 22, 40), l=(99, 75, 0, 0), ol=96, kvs=1, rs=2),
                                 O(r=(99, 45, 30, 45), l=(99, 50, 0, 0), ol=72, fc=9, kvs=3, rs=2),
                                 O(r=(99, 32, 24, 40), l=(99, 70, 0, 0), ol=80, fc=1, det=10, rs=2),
                                 O(r=(99, 50, 30, 45), l=(99, 40, 0, 0), ol=64, fc=12, kvs=3, rs=2),
                                 O(r=(99, 28, 20, 40), l=(99, 80, 0, 0), ol=74, fc=2, det=4),
                                 O(r=(99, 50, 30, 45), l=(99, 40, 0, 0), ol=58, fc=5, ff=20)],
     dict(fb=0, lfs=30, lpmd=2, lfw=4, lpms=2)),
    # plucked
    ("SOFT HARP", R_MELODY, 5, [O(r=(99, 35, 28, 55), l=(99, 70, 0, 0), ol=98, kvs=3, rs=2),
                                O(r=(99, 60, 35, 55), l=(99, 30, 0, 0), ol=60, fc=2, kvs=4, rs=2),
                                O(r=(99, 38, 30, 55), l=(99, 65, 0, 0), ol=80, det=8, kvs=2, rs=2),
                                O(r=(99, 65, 40, 55), l=(99, 25, 0, 0), ol=54, fc=4, kvs=4, rs=2),
                                O(ol=0), O(ol=0)],
     dict(fb=0, lpms=0)),
    ("ZITHER", R_MELODY, 2, [O(r=(99, 32, 28, 50), l=(99, 80, 0, 0), ol=98, kvs=2, rs=3),
                             O(r=(99, 70, 40, 55), l=(99, 25, 0, 0), ol=80, fc=3, kvs=4, rs=3),
                             O(r=(99, 34, 28, 50), l=(99, 78, 0, 0), ol=96, fc=1, det=9, kvs=2, rs=3),
                             O(r=(99, 65, 40, 55), l=(99, 35, 0, 0), ol=78, fc=2, kvs=3, rs=3),
                             O(r=(99, 70, 40, 55), l=(99, 30, 0, 0), ol=72, fc=5, kvs=4, rs=3),
                             O(r=(99, 80, 45, 55), l=(99, 20, 0, 0), ol=66, fc=1, rs=3)],
     dict(fb=6, lpms=0)),
    ("CLEAN GTR", R_COMP, 5, [O(r=(99, 40, 30, 55), l=(99, 65, 0, 0), ol=98, kvs=2, rs=2),
                              O(r=(99, 65, 35, 55), l=(99, 40, 0, 0), ol=72, fc=1, kvs=4, rs=2),
                              O(r=(99, 45, 32, 55), l=(99, 60, 0, 0), ol=82, det=9, kvs=2, rs=2),
                              O(r=(99, 70, 40, 55), l=(99, 30, 0, 0), ol=68, fc=3, kvs=4, rs=2),
                              O(r=(99, 40, 30, 55), l=(99, 65, 0, 0), ol=70, det=5),
                              O(r=(99, 75, 40, 55), l=(99, 20, 0, 0), ol=64, fc=2)],
     dict(fb=3, lpms=0)),
    # bass
    ("PICK BASS", R_BASS, 5, [O(r=(99, 35, 25, 70), l=(99, 80, 60, 0), ol=99, kvs=2),
                              O(r=(99, 70, 40, 70), l=(99, 55, 30, 0), ol=82, fc=1, kvs=5),
                              O(r=(99, 40, 30, 70), l=(99, 75, 55, 0), ol=80, det=8),
                              O(r=(99, 80, 45, 70), l=(99, 40, 20, 0), ol=74, fc=3, kvs=5),
                              O(ol=0), O(ol=0)],
     dict(fb=0, lpms=0)),
    ("SLAP BASS", R_BASS, 5, [O(r=(99, 45, 30, 70), l=(99, 75, 50, 0), ol=99, kvs=3),
                              O(r=(99, 75, 45, 70), l=(99, 40, 20, 0), ol=86, fc=1, kvs=7),
                              O(r=(99, 50, 35, 70), l=(99, 70, 45, 0), ol=82, det=9, kvs=2),
                              O(r=(99, 85, 50, 70), l=(99, 30, 10, 0), ol=80, fc=5, kvs=7),
                              O(ol=0), O(ol=0)],
     dict(fb=0, lpms=0)),
    ("SAW BASS", R_BASS, 1, [O(r=(99, 40, 30, 70), l=(99, 88, 75, 0), ol=99, kvs=1),
                             O(r=(99, 50, 35, 70), l=(99, 75, 60, 0), ol=84, kvs=3),
                             O(r=(99, 40, 30, 70), l=(99, 88, 75, 0), ol=88, fc=1, det=10, kvs=1),
                             O(r=(99, 55, 40, 70), l=(99, 70, 55, 0), ol=72, kvs=2),
                             O(r=(99, 60, 40, 70), l=(99, 70, 50, 0), ol=60, fc=1),
                             O(r=(99, 60, 40, 70), l=(99, 70, 50, 0), ol=70)],
     dict(fb=7, lpms=0)),
    ("WOOD BASS", R_BASS, 5, [O(r=(80, 35, 25, 70), l=(99, 70, 0, 0), ol=99, kvs=2, rs=1),
                              O(r=(80, 55, 35, 70), l=(99, 40, 0, 0), ol=62, kvs=4),
                              O(r=(80, 38, 28, 70), l=(99, 65, 0, 0), ol=78, fc=1, det=8, kvs=2, rs=1),
                              O(r=(80, 60, 40, 70), l=(99, 30, 0, 0), ol=50, fc=2, kvs=4),
                              O(ol=0), O(ol=0)],
     dict(fb=0, lpms=0)),
    # brass, winds and leads
    ("SYN BRASS", R_COMP, 22, [O(r=(70, 45, 35, 60), l=(99, 92, 88, 0), ol=96, kvs=1),
                               O(r=(55, 40, 35, 60), l=(99, 85, 78, 0), ol=82, kvs=3),
                               O(r=(70, 45, 35, 60), l=(99, 92, 88, 0), ol=90, det=10, kvs=1),
                               O(r=(70, 45, 35, 60), l=(99, 92, 88, 0), ol=90, det=4, kvs=1),
                               O(r=(70, 45, 35, 60), l=(99, 92, 88, 0), ol=86, fc=2, kvs=1),
                               O(r=(50, 40, 35, 60), l=(99, 85, 80, 0), ol=78, kvs=2)],
     dict(fb=6, pr=(80, 60, 99, 60), pl=(45, 50, 50, 50), lfs=35, lfd=50, lpmd=5, lfw=4, lpms=3)),
    ("SOFT HORNS", R_HELD, 5, [O(r=(55, 40, 35, 55), l=(99, 92, 90, 0), ol=96, kvs=1),
                               O(r=(45, 40, 35, 55), l=(99, 80, 76, 0), ol=72, kvs=2),
                               O(r=(55, 40, 35, 55), l=(99, 92, 90, 0), ol=88, det=9, kvs=1),
                               O(r=(45, 40, 35, 55), l=(99, 78, 74, 0), ol=68, kvs=2),
                               O(r=(55, 40, 35, 55), l=(99, 92, 90, 0), ol=82, det=5),
                               O(r=(45, 40, 35, 55), l=(99, 76, 72, 0), ol=62)],
     dict(fb=3, lfs=33, lfd=60, lpmd=4, lfw=4, lpms=3)),
    ("AIR FLUTE", R_MELODY, 16, [O(r=(60, 40, 35, 60), l=(99, 95, 92, 0), ol=98, kvs=1),
                                 O(r=(65, 50, 40, 60), l=(99, 70, 60, 0), ol=54, fc=1, kvs=2),
                                 O(r=(70, 50, 40, 60), l=(99, 60, 50, 0), ol=40, fc=2),
                                 O(r=(80, 60, 40, 60), l=(99, 40, 20, 0), ol=48, fc=3),
                                 O(r=(60, 40, 35, 60), l=(99, 80, 70, 0), ol=60, fc=5),
                                 O(r=(90, 70, 40, 60), l=(99, 40, 20, 0), ol=56, fc=7, ff=50)],
     dict(fb=7, lfs=34, lfd=55, lpmd=4, lfw=4, lpms=3)),
    ("REED LEAD", R_MELODY, 16, [O(r=(75, 40, 35, 60), l=(99, 92, 88, 0), ol=98, kvs=1),
                                 O(r=(70, 45, 40, 60), l=(99, 85, 78, 0), ol=78, fc=2, kvs=3),
                                 O(r=(70, 45, 40, 60), l=(99, 80, 70, 0), ol=60, fc=3),
                                 O(r=(80, 50, 40, 60), l=(99, 70, 60, 0), ol=50, fc=1),
                                 O(r=(70, 45, 40, 60), l=(99, 85, 80, 0), ol=64, fc=2),
                                 O(r=(80, 50, 40, 60), l=(99, 70, 60, 0), ol=52, fc=3)],
     dict(fb=4, lfs=35, lfd=50, lpmd=5, lfw=4, lpms=3)),
    ("SAW LEAD", R_MELODY, 1, [O(r=(99, 40, 35, 60), l=(99, 92, 88, 0), ol=98),
                               O(r=(99, 45, 40, 60), l=(99, 88, 82, 0), ol=88, fc=1, kvs=2),
                               O(r=(99, 40, 35, 60), l=(99, 92, 88, 0), ol=92, fc=1, det=11),
                               O(r=(99, 45, 40, 60), l=(99, 88, 82, 0), ol=80, kvs=2),
                               O(r=(99, 50, 40, 60), l=(99, 85, 80, 0), ol=68, fc=1),
                               O(r=(99, 50, 40, 60), l=(99, 85, 80, 0), ol=82)],
     dict(fb=7, lfs=35, lfd=60, lpmd=6, lfw=4, lpms=3)),
    # strings, pads, voices
    ("STR ENSMB", R_HELD, 5, [O(r=(45, 35, 30, 45), l=(99, 95, 92, 0), ol=96, det=4),
                              O(r=(45, 35, 30, 45), l=(99, 85, 80, 0), ol=72, kvs=1),
                              O(r=(45, 35, 30, 45), l=(99, 95, 92, 0), ol=92, det=10),
                              O(r=(45, 35, 30, 45), l=(99, 85, 80, 0), ol=70, fc=1, kvs=1),
                              O(r=(45, 35, 30, 45), l=(99, 95, 92, 0), ol=86, fc=2, det=7),
                              O(r=(45, 35, 30, 45), l=(99, 85, 80, 0), ol=66, fc=1)],
     dict(fb=5, lfs=32, lfd=50, lpmd=3, lfw=4, lpms=3)),
    ("WARM PADS", R_HELD, 5, [O(r=(35, 25, 30, 35), l=(99, 95, 92, 0), ol=96, det=5),
                              O(r=(30, 25, 30, 35), l=(90, 90, 85, 0), ol=58, kvs=1),
                              O(r=(35, 25, 30, 35), l=(99, 95, 92, 0), ol=92, det=9),
                              O(r=(28, 25, 30, 35), l=(88, 90, 85, 0), ol=52, fc=2),
                              O(r=(35, 25, 30, 35), l=(99, 95, 92, 0), ol=84, fc=0, det=7),
                              O(r=(30, 25, 30, 35), l=(85, 90, 85, 0), ol=48)],
     dict(fb=2, lfs=28, lfd=60, lpmd=4, lamd=4, lfw=4, lpms=2)),
    ("VOX PADS", R_HELD, 19, [O(r=(40, 30, 30, 40), l=(99, 95, 92, 0), ol=96),
                              O(r=(45, 35, 30, 40), l=(99, 80, 70, 0), ol=60, fc=3, kvs=1),
                              O(r=(45, 35, 30, 40), l=(99, 75, 65, 0), ol=52, fc=5),
                              O(r=(40, 30, 30, 40), l=(99, 95, 92, 0), ol=90, fc=1, det=10),
                              O(r=(40, 30, 30, 40), l=(99, 95, 92, 0), ol=86, fc=2, det=4),
                              O(r=(45, 35, 30, 40), l=(99, 80, 70, 0), ol=62, fc=1)],
     dict(fb=1, lfs=30, lfd=55, lpmd=5, lfw=4, lpms=3)),
    ("SWEEP PADS", R_HELD, 5, [O(r=(40, 30, 30, 35), l=(99, 95, 92, 0), ol=94, det=4),
                               O(r=(15, 20, 25, 35), l=(99, 50, 85, 0), ol=82, fc=1),
                               O(r=(40, 30, 30, 35), l=(99, 95, 92, 0), ol=90, det=10),
                               O(r=(12, 18, 25, 35), l=(99, 40, 85, 0), ol=78, fc=2),
                               O(r=(40, 30, 30, 35), l=(99, 95, 92, 0), ol=80, fc=0, det=7),
                               O(r=(18, 20, 25, 35), l=(99, 60, 80, 0), ol=70, fc=1)],
     dict(fb=4, lfs=20, lfd=40, lpmd=3, lfw=4, lpms=2)),
    # organs
    ("PERC ORGAN", R_HELD, 32, [O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=92),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=86, fc=0),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=86, fc=2),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=72, fc=4),
                                O(r=(99, 60, 99, 85), l=(99, 0, 0, 0), ol=88, fc=3, kvs=2),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=70, fc=8)],
     dict(fb=0, lfs=62, lpmd=2, lfw=4, lpms=3)),
    ("ROCK ORGAN", R_HELD, 32, [O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=92),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=88, fc=0),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=90, fc=2),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=82, fc=3),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=80, fc=4),
                                O(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=80, fc=1, det=9)],
     dict(fb=5, lfs=70, lpmd=4, lfw=4, lpms=3)),
]
assert len(BANK) <= 27 and len({b[0] for b in BANK}) == len(BANK) and all(len(b[0]) <= 10 for b in BANK)


def read_levels():
    lv = {}
    if LEVELS.exists():
        for ln in LEVELS.read_text().splitlines():
            if ln and not ln.startswith("#"):
                name, d = ln.rsplit(None, 1)
                lv[name] = int(d)
    return lv


def build(lv):
    """the voices with each one's carrier offset (output level steps) applied"""
    out = []
    for name, role, alg, ops, kw in BANK:
        d = lv.get(name, 0)
        ops2 = [dict(o) for o in ops]
        for c in CARRIERS[alg]:
            if ops2[c - 1]["ol"]:
                ops2[c - 1]["ol"] = max(1, min(99, ops2[c - 1]["ol"] + d))
        out.append((name, role, voice(name, alg, ops2, **kw)))
    return out


def measure(voices):
    """loudness (LUFS) of each voice through the unit's render, and of the factory patches (F1..F8) the same way"""
    import numpy as np
    from level_presets import lufs, SEG
    fac_role = {"TINE EP": R_COMP, "BELL": R_MELODY, "FM BASS": R_BASS, "BRASS": R_COMP, "PAD": R_HELD,
                "MARIMBA": R_MELODY, "ORGAN": R_HELD, "PLUCK": R_MELODY}
    recs = [(n, fac_role[n], v) for n, v in PATCHES] + voices
    tmp = ROOT / "build/host/fm6_bank_in.bin"
    raw = ROOT / "build/host/fm6_bank.raw"
    tmp.write_bytes(b"".join(bytes([r]) + bytes(pack(v)) for _, r, v in recs))
    subprocess.run([str(TOOL), str(tmp), str(raw)], check=True)
    d = np.fromfile(raw, np.int32).astype(float) / 32768.0
    seg = len(d) // len(recs)
    assert seg * len(recs) == len(d) and abs(seg - SEG) < 64, (seg, SEG)
    res = [(n, lufs(d[i * seg:(i + 1) * seg]), np.abs(d[i * seg:(i + 1) * seg]).max()) for i, (n, _, _) in
           enumerate(recs)]
    return res[:len(PATCHES)], res[len(PATCHES):]


def syx(voices):
    """a 32-voice bulk dump: format 9, 4096 bytes, checksum"""
    data = []
    for _, _, v in voices:
        data += pack(v)
    while len(data) < 32 * 128:
        data += pack(INIT)
    cs = (-sum(data)) & 0x7F
    return bytes([0xF0, 0x43, 0x00, 0x09, 0x20, 0x00] + data + [cs, 0xF7])


def main():
    lv = read_levels()
    if "--measure" in sys.argv:
        for it in range(6):
            fac, mine = measure(build(lv))
            target = float(sorted(x for _, x, _ in fac)[len(fac) // 2])
            moved = 0
            for name, x, _ in mine:
                err = target - x                      # dB short of the target: up (an output level step ~0.75 dB)
                if abs(err) > 0.75:
                    lv[name] = lv.get(name, 0) + int(round(err / 0.75 * 0.8))
                    moved += 1
            print(f"fm6 bank: pass {it + 1}, target {target:.1f} LUFS, {moved} moved")
            if not moved:
                break
        LEVELS.write_text("# tools/gen_fm6_bank.py --measure: each voice's carriers, output level steps\n" +
                          "".join(f"{n} {lv.get(n, 0)}\n" for n, _, _, _, _ in BANK))
        fac, mine = measure(build(lv))
        target = float(sorted(x for _, x, _ in fac)[len(fac) // 2])
    else:
        fac, mine = None, None
    voices = build(lv)
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "livenperf-fm6.syx").write_bytes(syx(voices))
    txt = ["LIVEnPERF FM6 example bank (LIVEnPERF's own voices; GPL-3.0-only). 32-voice bulk dump: the voices below,",
           "then init voices. Written by tools/gen_fm6_bank.py; the levels matched to FM6's factory patches.", ""]
    for i, (name, role, _) in enumerate(voices):
        m = f"  {mine[i][1]:6.1f} LUFS (factory median {target:.1f}), peak {mine[i][2]:.2f}" if mine else ""
        txt.append(f"B{i + 1:<3d}{name:<11s}{['bass', 'held', 'comping', 'melody'][role]:<8s}{m}")
    (OUT / "livenperf-fm6.txt").write_text("\n".join(txt) + "\n")
    print(f"fm6 bank: {len(voices)} voices -> {OUT / 'livenperf-fm6.syx'}")


if __name__ == "__main__":
    main()
