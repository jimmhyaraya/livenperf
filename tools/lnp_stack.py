#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF: the worst-case stack, from the firmware's disassembly (build/felucca.dis, tools/build.py).

Each function's frame is read from its own code (the registers it pushes, what it takes off sp); the calls from its
direct `call`s. From each root (the audio interrupt, TIMER5, the main loop) the deepest chain of frames is the
worst case that root can need. Indirect calls (through a register) and recursion are listed: their depth is not
known from here, so the figure is a lower bound when they appear on a chain.

usage: lnp_stack.py build/felucca.dis [--sample NAME]"""
import re
import sys
from collections import defaultdict

FUNC = re.compile(r"^()([A-Za-z_.$][\w.$]*):\s*$")             # (the toolchain's objdump: "name:" alone)
INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")
CALL = re.compile(r"\bcall\s+-?\d+\s+<([^+>:\s]+)")
PUSH = re.compile(r"\[--sp\]\s*=\s*\{([^}]*)\}")
SPADD = re.compile(r"\bsp\s*\+=\s*-(\d+)\b|\bsp\s*=\s*sp\s*-\s*(\d+)\b|\bsp\s*-=\s*(\d+)\b")
INDIRECT = re.compile(r"\bcall\s+r\d+\b|\bcallr\b|\bcall\s+\(")
ROOTS = ["fm1_alnk0_irq", "isr_alnk0", "fm1_timer5_irq", "isr_timer5", "fm1_main", "fm1_fault_c"]


def regs(lst):
    n = 0
    for part in lst.split(","):
        part = part.strip()
        m = re.fullmatch(r"r(\d+)\s*-\s*r(\d+)", part)
        if m:
            n += abs(int(m.group(2)) - int(m.group(1))) + 1
        elif part:
            n += 1
    return n


def parse(text):
    frames, calls, indirect, first = {}, defaultdict(set), set(), {}
    cur = None
    for ln in text.splitlines():
        m = FUNC.match(ln)
        if m:
            cur = m.group(2)
            frames.setdefault(cur, 0)
            first[cur] = []
            continue
        if cur is None:
            continue
        mi = INSN.match(ln)
        if not mi:
            continue
        t = mi.group(3)
        if len(first[cur]) < 40:
            first[cur].append(t)
        for p in PUSH.findall(t):
            frames[cur] += 4 * regs(p)
        for a, b, c in SPADD.findall(t):
            frames[cur] += int(a or b or c)
        mc = CALL.search(t)
        if mc:
            calls[cur].add(mc.group(1).strip())
        elif INDIRECT.search(t):
            indirect.add(cur)
    return frames, calls, indirect, first


def worst(root, frames, calls):
    best, rec = {}, set()

    def go(f, stack):
        if f in stack:
            rec.add(f)
            return 0, [f + " (recursion)"]
        if f in best:
            return best[f]
        stack.add(f)
        d, path = 0, []
        for g in calls.get(f, ()):
            if g in frames:
                gd, gp = go(g, stack)
                if gd > d:
                    d, path = gd, gp
        stack.discard(f)
        best[f] = (frames.get(f, 0) + d, [f] + path)
        return best[f]

    sys.setrecursionlimit(10000)
    return go(root, set()), rec


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    text = open(sys.argv[1], encoding="utf-8", errors="replace").read()
    frames, calls, indirect, first = parse(text)
    if not frames:
        print("lnp_stack: no function found; the first lines:")
        for ln in [x for x in text.splitlines() if x.strip()][:25]:
            print("lnp_stack: | " + ln)
        return 0
    if "--sample" in sys.argv:
        name = sys.argv[sys.argv.index("--sample") + 1]
        print(f"lnp_stack: the first instructions of {name}:")
        for t in first.get(name, []):
            print("lnp_stack:   " + t)
    print(f"lnp_stack: {len(frames)} functions, {sum(1 for f in frames if frames[f])} with a frame, "
          f"{len(indirect)} with indirect calls")
    for f in sorted(frames, key=lambda x: -frames[x])[:15]:
        print(f"lnp_stack:   frame {frames[f]:6d} B  {f}")
    for r in ROOTS:
        if r not in frames:
            continue
        (d, path), rec = worst(r, frames, calls)
        ind = [f for f in path if f in indirect]
        print(f"lnp_stack: {r}: worst {d} B through {len(path)} calls: " + " > ".join(
            f"{f}({frames.get(f.split(' ')[0], 0)})" for f in path))
        if ind:
            print(f"lnp_stack:   indirect calls on that chain (not counted past): {', '.join(ind)}")
        if rec:
            print(f"lnp_stack:   recursion reached: {', '.join(sorted(rec))}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
