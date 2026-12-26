#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF: what fills the app's flash (XIP). objdump -t of build/felucca.elf on stdin: the biggest symbols
(code and constants) and the totals by kind. tools/lnp_size.py < syms.txt"""
import re
import sys

XIP_LO, XIP_HI = 0x02000120, 0x02000120 + 0x8DFBC
rows = []
for ln in sys.stdin:
    p = ln.split()
    if len(p) < 5 or not re.fullmatch(r"[0-9a-fA-F]{8}", p[0]):
        continue
    try:
        addr, size = int(p[0], 16), int(p[-2], 16)
    except ValueError:
        continue
    if not (XIP_LO <= addr < XIP_HI) or not size:
        continue
    kind = "F" if " F " in ln else "O"
    rows.append((size, kind, p[-1]))
seen, uniq = set(), []
for r in sorted(rows, reverse=True):
    if r[2] not in seen:
        seen.add(r[2])
        uniq.append(r)
code = sum(s for s, k, _ in uniq if k == "F")
data = sum(s for s, k, _ in uniq if k == "O")
print(f"lnp_size: XIP {XIP_HI - XIP_LO} B; symbols: code {code} B, constants {data} B")
for s, k, n in uniq:                                   # (every symbol: the review of what fills the flash)
    print(f"lnp_size: {s:7d} {k} {n}")
