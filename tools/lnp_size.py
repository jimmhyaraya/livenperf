#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF: what fills the app's flash (XIP). objdump -t of build/felucca.elf on stdin: the biggest symbols
(code and constants) and the totals by kind. tools/lnp_size.py [SRC_DIR] < syms.txt
With SRC_DIR (firmware/src): also the totals by source file (the build is one unit, felucca.c: a symbol is put in the
file that defines it, found by its name; a static function the compiler inlined counts where it was inlined), the
engines' (eng_*.c with their helpers) first as lnp_size_eng lines"""
import re
import sys

XIP_LO, XIP_HI = 0x02000120, 0x02000120 + 0x85FBC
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

if len(sys.argv) > 1:                                  # (Jim 2026-12-13: the flash each engine takes)
    import os
    src = sys.argv[1]
    owner = {}
    defn = re.compile(r"^(?!typedef|extern|#|\s)[A-Za-z_][\w \t\*]*?\b([A-Za-z_]\w*)\s*(\(|\[|=)")
    for fn in sorted(os.listdir(src)):
        if not fn.endswith(".c"):
            continue
        with open(os.path.join(src, fn), errors="replace") as f:
            for ln in f:
                m = defn.match(ln)
                if m and not ln.rstrip().endswith(";") or (m and m.group(2) in "[=" ):
                    owner.setdefault(m.group(1), fn)
    fn1 = re.compile(r"^([A-Za-z_]\w*)\s*\(")       # (a definition with the name on its own line)
    for fn in sorted(os.listdir(src)):
        if fn.endswith(".c"):
            with open(os.path.join(src, fn), errors="replace") as f:
                for ln in f:
                    m = fn1.match(ln)
                    if m and not ln.rstrip().endswith(";"):
                        owner.setdefault(m.group(1), fn)
    pre = {}                                           # (a name made by a macro: the file most names of its prefix
    for nm, fn in owner.items():                       # are in, e.g. analog_render_f: eng_analog.c)
        k = nm.split("_")[0].lower()
        pre.setdefault(k, {}).setdefault(fn, 0)
        pre[k][fn] += 1
    for k, d in pre.items():
        pre[k] = max(d.items(), key=lambda x: x[1])[0]
    # helpers that belong to one engine
    HELP = {"je_dx7.c": "eng_fm6.c", "je_dx7_core.c": "eng_fm6.c", "fm6_bank.c": "eng_fm6.c", "phys_dsp.c": "eng_phys.c", "phys_symp.c": "eng_phys.c"}
    tot, other = {}, 0
    for s_, k, n in uniq:
        f = owner.get(n.split(".")[0]) or pre.get(n.split("_")[0].lower())
        if f is None:
            other += s_
            continue
        f = HELP.get(f, f)
        tot[f] = tot.get(f, 0) + s_
    for f, s_ in sorted(tot.items(), key=lambda x: -x[1]):
        print(f"lnp_size_{'eng' if f.startswith('eng_') else 'file'}: {s_:7d} {f}")
    print(f"lnp_size_file: {other:7d} (not found by name: the compiler's, libgcc, the tables)")
