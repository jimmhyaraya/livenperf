#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF: where the code a block of audio runs lies in an image, against a measured one.

    python3 tools/lnp_place.py BASE.txt NEW.txt

The two files are symbol tables as the release build prints them (release.yml, the log's groups "lnp_syms <board>":
objdump -t, .text). On the SMK-37 Pro the same source costs 4 points more or less with where its code lies in the
flash (2.6 against its own -test build, 2026-12-24), and nothing here predicts that: this says what MOVED against a
build whose load is known, so a build is not measured blind. What it knows from measures:
  - the drums' voices apart from each other (0344b94c: three places) cost 5 points with the drums alone.
    (The 2.6's own -test build is as heavy with its drums together: this does not see that one.)
The exit code is 1 when the build is not worth measuring by that; 0 otherwise, which is not a promise."""
import re
import sys

HOT = ("mix_block", "mix_part_run", "beat_run", "dbt_render", "drums_mix", "fm1_alnk0_irq", "fm1_timer5_irq",
       "dco_render", "dco_post", "pro_render")
DRUMS = re.compile(r"^(dv_\w+_run|dv_out|dv_metal_mix|beat_run|dbt_render)$")
WAY = 4096          # a 16 KB cache of 4 ways, as other chips of the maker's have (not confirmed for this one)


def table(path):
    t = {}
    for ln in open(path):
        m = re.match(r"^([0-9a-f]{8}) .{7} \.text\s+([0-9a-f]{8}) (\w+)$", ln)
        if m and " F " in ln:
            t[m[3]] = (int(m[1], 16), int(m[2], 16))
    if not t:
        raise SystemExit(f"{path}: no function of .text (a table of release.yml's lnp_syms?)")
    return t


def drums(t):
    d = sorted((a, s, n) for n, (a, s) in t.items() if DRUMS.match(n))
    span = d[-1][0] + d[-1][1] - d[0][0]
    return span, sum(s for _, s, _ in d), d


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    base, new = table(sys.argv[1]), table(sys.argv[2])
    print(f"{'function':<16} {'base':>10} {'new':>10} {'moved':>8} {'size':>6} {'grew':>6}  same place in a way")
    same = 0
    for n in HOT:
        if n not in base or n not in new:
            print(f"{n:<16} {'-' if n not in base else hex(base[n][0]):>10} {'-' if n not in new else hex(new[n][0]):>10}"
                  "   (not a function of its own in one of them)")
            continue
        (a, s), (b, z) = base[n], new[n]
        w = (a - b) % WAY == 0
        same += w and s == z
        print(f"{n:<16} {a:#10x} {b:#10x} {b - a:>+8} {z:>6} {z - s:>+6}  {'yes' if w else 'no'}")
    changed = sorted((a, n, new[n][1] - s) for n, (a, s) in base.items() if n in new and new[n][1] != s)
    gone = sorted((a, n) for n, (a, s) in base.items() if n not in new)
    end = max(base[n][0] + base[n][1] for n in ("mix_block", "fm1_timer5_irq", "drums_mix") if n in base)
    pre = [(n, d) for a, n, d in changed if a < end] + [(n, "gone") for a, n in gone if a < end]
    print(f"\nfunctions of the base up to the end of its mix, drums and interrupts ({end:#x}) that changed: {len(pre)}")
    for n, d in pre[:40]:
        print(f"    {n} {d if d == 'gone' else format(d, '+d')}")
    bs, bz, _ = drums(base)
    ns, nz, nd = drums(new)
    print(f"\nthe drums' voices: {nz} B within {ns} B (base: {bz} B within {bs} B)")
    apart = ns > 2 * nz
    if apart:
        for a, s, n in nd:
            print(f"    {a:#x} {n}")
        print("NOT WORTH MEASURING: the drums' voices lie apart (0344b94c: 5 points more with the drums alone)")
    else:
        print(f"nothing known against measuring it; {same} of {len(HOT)} at the base's place in a way and of its size")
    return 1 if apart else 0


if __name__ == "__main__":
    sys.exit(main())
