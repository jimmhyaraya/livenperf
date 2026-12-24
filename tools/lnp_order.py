#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.7: the list in firmware/app.ld of the functions a block of audio runs, in their groups.

The image used to come out in the order the code is included, so a version that made an engine or a screen larger moved
every function after it, and with them what a block costs on the keyboard (DevOps, 2.7 on the SMK-37 Pro: J-106). The
groups are named in the source, around the includes of engines.c and felucca.c (#pragma clang section text=".text.lnp_a"
.. "_d"); JieLi's compiler (clang 4.0.1) does not know that pragma and gives every function its own section,
.text.<name> (-ffunction-sections), so app.ld names each one. This makes that list with the host's clang (5 or later):
every function of each group, either board, compiled without optimizing so none is missing for being inlined here.
Before the groups go the functions a block of audio was counted to run (firmware/lnp_hot.txt, tools/lnp_hot.py): the
common ones together, then each engine's own together, so that what one block needs lies in as few places as it can.

    python3 tools/lnp_order.py           write the list into firmware/app.ld
    python3 tools/lnp_order.py --check   1 if app.ld's list is not the one the source gives (tests/run_tests.sh)
    python3 tools/lnp_order.py --syms F  F = "objdump -t" of a linked image: 1 if a listed function lies after one that
                                         is not listed (release.yml, after each build); 0 and "not checked" if the
                                         table does not read as one
"""
import collections, pathlib, re, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
LD = ROOT / "firmware/app.ld"
BEGIN, END = "        /* lnp_order: begin (tools/lnp_order.py) */\n", "        /* lnp_order: end */\n"
CC = ["clang", "--target=thumbv7m-none-eabi", "-mfloat-abi=soft", "-ffreestanding", "-fno-builtin", "-std=gnu99", "-w",
      "-DJE_TAB_RAM=1", "-Ibuild/gen", "-Ifirmware/src", "-Ifirmware/hal"]
# run every block too, outside the groups' files (QA, d52e2c81): with the first group
EXTRA = ["uac_tap", "uac_tap48", "uac_render_start", "eng_live", "vel_map_e", "vel_map_t"]


def no_asm(s):                          # the HAL's inline assembly is the target's: out, for the host's clang
    out, i, rx = [], 0, re.compile(r"\b(__asm__|asm)\s*(volatile|__volatile__)?\s*\(")
    while True:
        m = rx.search(s, i)
        if not m:
            return "".join(out) + s[i:]
        out.append(s[i:m.start()])
        j, d, q = m.end(), 1, False
        while d:
            c = s[j]
            if q:
                if c == "\\":
                    j += 1
                elif c == '"':
                    q = False
            elif c == '"':
                q = True
            elif c == "(":
                d += 1
            elif c == ")":
                d -= 1
            j += 1
        i = j


def groups():
    g = collections.OrderedDict((k, collections.OrderedDict()) for k in "abcd")
    with tempfile.TemporaryDirectory() as tmp:
        for board in (["-DBOARD_SMK37=1"], []):
            pre = subprocess.run(CC + board + ["-E", "-P", "firmware/src/felucca.c"], cwd=ROOT, capture_output=True, text=True, check=True).stdout
            i, o = pathlib.Path(tmp, "f.i"), pathlib.Path(tmp, "f.o")
            i.write_text(no_asm(pre))
            subprocess.run(CC + ["-O0", "-ffunction-sections", "-c", str(i), "-o", str(o)], check=True)
            rows = []
            for l in subprocess.run(["llvm-objdump", "-t", str(o)], capture_output=True, text=True, check=True).stdout.splitlines():
                m = re.match(r"^([0-9a-f]{8}) (.{7}) \.text\.lnp_([abcd])\s+[0-9a-f]{8} (\S+)$", l)
                if m and "F" in m[2]:
                    rows.append((m[3], int(m[1], 16), m[4]))
            for k, _, n in sorted(rows):
                g[k][n] = 1
    for n in EXTRA:
        g["a"][n] = 1
    return g


def hot():                                  # firmware/lnp_hot.txt (tools/lnp_hot.py): what a block runs, first and together
    g = collections.OrderedDict()
    for l in (ROOT / "firmware/lnp_hot.txt").read_text().splitlines():
        if l and not l.startswith("#"):
            k, names = l.split(":", 1)
            g["hot, " + k.strip()] = collections.OrderedDict((n, 1) for n in names.split())
    return g


def text(g):
    out, seen = [BEGIN], set()
    h = hot()
    h.update(g)
    for k, names in h.items():
        line = f"        /* {k} */"
        for n in names:
            if n in seen:
                continue
            seen.add(n)
            w = f" *(.text.{n})"
            if len(line) + len(w) > 118:
                out.append(line + "\n")
                line = "         "
            line += w
        out.append(line + "\n")
    return "".join(out + [END])


def syms(path, s):
    listed = set(re.findall(r"\*\(\.text\.(\w+)\)", s))
    rows = []
    for l in open(path, errors="replace"):
        m = re.match(r"^([0-9a-fA-F]{8,16}) (.{7}) \.text\s+[0-9a-fA-F]+ (\S+)$", l.rstrip())
        if m and "F" in m[2]:
            rows.append((int(m[1], 16), m[3]))
    rows.sort()
    tabs = []                               # (Auditor, 24-Dec) the tables the audio reads (LNP_TAB_HOT): before its code
    for l in open(path, errors="replace"):
        m = re.match(r"^([0-9a-fA-F]{8,16}) .{7} \.text\s+[0-9a-fA-F]+ (TANH_Q15|JUNO_CUT|JUNO_K106|JUNO_PULL106|PRO_G)$", l.rstrip())
        if m:
            tabs.append((int(m[1], 16), m[2]))
    ins = [a for a, n in rows if n in listed]
    if len(ins) < 100 or len(rows) - len(ins) < 100:
        print(f"lnp_order: not checked ({len(ins)} listed functions and {len(rows) - len(ins)} others in the table)")
        return 0
    late = [(a, n) for a, n in rows if n not in listed and ins[0] < a < ins[-1]]
    print(f"lnp_order: {len(ins)} listed functions, 0x{ins[0]:08x} to 0x{ins[-1]:08x}; {len(late)} others among them")
    for a, n in late[:8]:
        print(f"lnp_order:   0x{a:08x} {n}")
    far = [(a, n) for a, n in tabs if a > ins[0]]
    print(f"lnp_order: {len(tabs)} tables of the audio, {len(far)} after its code")
    late += far
    print("lnp_order: ORDER " + ("NOT MET" if late or len(tabs) != 5 else "MET"))
    return 1 if late or len(tabs) != 5 else 0


def main():
    s = LD.read_text()
    if "--syms" in sys.argv:
        return syms(sys.argv[sys.argv.index("--syms") + 1], s)
    a, b = s.index(BEGIN), s.index(END) + len(END)
    new = text(groups())
    if "--check" in sys.argv:
        if s[a:b] != new:
            print("lnp_order: firmware/app.ld's list is not the source's: python3 tools/lnp_order.py")
            return 1
        print("lnp_order: app.ld's list is the source's")
        return 0
    LD.write_text(s[:a] + new + s[b:])
    return 0


if __name__ == "__main__":
    sys.exit(main())
