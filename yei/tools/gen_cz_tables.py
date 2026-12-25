#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF Yei Edition: J-CZ1's tables (shared/engines/je_cz1.c), written as shared/engines/je_cz1_tables.h (kept in the
tree: no build step needs this script; run it again only to change a table).
    gen_cz_tables.py OUT.h
CZ_EXP  2^(i / 64) * 16384, i = 0..64: the DCA's level (linear in dB over 13 octaves, 78 dB) to an amplitude
CZ_LOG  the level of the amplitude s / 127 (the SUS fader), 1/16: 13 * 4096 + 4096 * log2(s / 127), 0 at s = 0"""
import math
import sys
from pathlib import Path


def rows(vals, per, fmt):
    out = []
    for i in range(0, len(vals), per):
        out.append("    " + ", ".join(fmt % v for v in vals[i:i + per]) + ",")
    return "\n".join(out)


def main(out):
    exp = [round(16384 * 2 ** (i / 64)) for i in range(65)]
    log = [0] + [max(0, round(13 * 4096 + 4096 * math.log2(s / 127))) for s in range(1, 128)]
    txt = f"""/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* je_cz1.c's tables, from the J Edition (tools/gen_cz_tables.py there writes them): do not edit */
#pragma once
/* 16384 * 2^(i / 64): the DCA's level to an amplitude (an octave, interpolated) */
static const uint16_t CZ_EXP[65] = {{
{rows(exp, 13, "%d")}
}};
/* the DCA's level (65536 an octave, 13 octaves = full; here / 16) of the amplitude s / 127 */
static const uint16_t CZ_LOG[128] = {{
{rows(log, 16, "%d")}
}};
"""
    Path(out).write_text(txt)
    print(f"cz tables -> {out}")


if __name__ == "__main__":
    main(sys.argv[1])
