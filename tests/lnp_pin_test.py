#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF 2.7: tools/build.py LNP_PIN: the bytes that put mix_block a whole number of cache ways from a measured place."""
import sys
from pathlib import Path

sys.argv = ["build.py"]
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build  # noqa: E402

fails = 0


def check(ok, what):
    global fails
    if not ok:
        fails += 1
        print("FAIL:", what)


def table(addr):
    return f"02000120         .text\t\t 00000000 _start\n{addr:08x} l     F .text\t\t 00002b4a mix_block\n0201a000 l     F .text\t\t 00000010 mix_block_x\n"


ref = build.pin_ref("smk37")
check(ref == 0x02010768 and build.pin_ref("fm1") == 0x0200FB96 and build.pin_ref("nobody") is None, "the measured places")
check(build.pin_pad(table(ref), ref) == 0, "already there: nothing")
check(build.pin_pad(table(ref + 142), ref) == 4096 - 142, "142 bytes further: the rest of a way")
check(build.pin_pad(table(ref - 350), ref) == 350, "350 bytes before: 350")
check(build.pin_pad(table(ref + 3 * 4096), ref) == 0, "whole ways apart: nothing")
for d in (1, 48, 4095, 5000, -7000):
    p = build.pin_pad(table(ref + d), ref)
    check(0 <= p < 4096 and (ref + d + p - ref) % 4096 == 0, f"{d}: {p} bytes bring it to its place")
try:
    build.pin_pad("02000120 .text 0 _start\n", ref)
    check(False, "no mix_block: said")
except SystemExit:
    pass
# (measure X.Y.7 and the 8 bytes of mix_part_run) several places at once, each moved by the bytes before the ones before it
def table3(a, b, c, size=0x17e2):
    return (f"{a:08x} l     F .text\t\t 0000089e dco_render\n{b:08x} l     F .text\t\t 000002b6 dco_post\n"
            f"0200ca50 l     F .text\t\t {size:08x} mix_part_run\n{c:08x} l     F .text\t\t 00002b4a mix_block\n")


check(build.pin_sym(table3(0x2000200, 0x2000b00, 0x2011768), "mix_part_run") == (0x200CA50, 0x17E2), "a function's place and size")
check(build.pin_sym(table3(1, 2, 3), "dco") is None, "a name's part is not it")
r3 = [("dco_render", build.pin_ref("smk37:dco_render")), ("dco_post", build.pin_ref("smk37:dco_post")), ("mix_block", ref)]
check(r3[0][1] == 0x020569F6 and r3[1][1] == 0x020579E4, "the J-106's measured places")
at = [0x2000200, 0x2000200 + 0x89E, 0x2011768 + 0xBB8]
pads = build.pin_plan(table3(*at), r3, [0, 0, 0])
moved = [at[0] + pads[0], at[1] + pads[0] + pads[1], at[2] + sum(pads)]
check(all((m - r[1]) % 4096 == 0 for m, r in zip(moved, r3)), f"three places with {pads}: all at theirs")
check(pads[1] == (0x020579E4 - 0x020569F6 - 0x89E) % 4096, "between the two renders: what the 2.6.2 has between them")
check(build.pin_plan(table3(*moved), r3, pads) == pads, "there already: the same bytes")
p2 = build.pin_plan(table3(moved[0], moved[1], moved[2] + 8), r3, pads)
check(p2[:2] == pads[:2] and p2[2] == (pads[2] - 8) % 4096, "the last one 8 bytes further: only its own bytes change")
check(build.pin_fill(0x17E2, 0x17EA, 0, 0x17E2) == 4, "8 bytes short: four instructions, taken for 2 bytes each")
check(build.pin_fill(0x17F2, 0x17EA, 4, 0x17E2) == 2, "four made it 16 bytes longer: 4 bytes each, two")
check(build.pin_fill(0x17A8, 0x179E, 0, 0x17A8) == 0, "longer than the measured one: none")
check(build.pin_fill(0x17E2, 0x17E5, 0, 0x17E2) == 0, "an odd number of bytes: none")
check(build.pin_fill(0x1700, 0x17EA, 0, 0x1700) == 0, "more than sixteen: none")
check(build.pin_ref("smk37:mix_part_run_size") == 0x17EA, "mix_part_run's measured size")
# (the coordinator 2026-12-25) the bytes do not fit: a release stops; a measuring build, a -test package and a build
# that is no release go on without them, and say so
import os  # noqa: E402


def no_fit(*a):
    if not a:
        return (b"", table(ref + 142), "", "")
    raise SystemExit("overflow")


def pinned(rel, env):
    keep_build, keep_rel, keep_board = build.build_app, build.LNP_REL, build.BOARD
    for k in ("LNP_ID_Z", "LNP_TEST"):
        os.environ.pop(k, None)
    os.environ.update(env)
    build.build_app, build.LNP_REL, build.BOARD = no_fit, rel, "smk37"
    plain = (b"", table(ref + 142), "", "")
    try:
        return build.pin_app(plain) == plain
    except SystemExit:
        return None
    finally:
        build.build_app, build.LNP_REL, build.BOARD = keep_build, keep_rel, keep_board
        for k in env:
            os.environ.pop(k, None)


check(pinned(27, {}) is None, "a release whose pin does not fit: it must stop")
check(pinned(None, {}) is True, "not a release: built without the pin")
check(pinned(27, {"LNP_ID_Z": "8"}) is True, "a measuring build: built without the pin")
check(pinned(27, {"LNP_TEST": "1"}) is True, "a -test package: built without the pin")
build.BOARD, keep = "nobody", build.BOARD
build.LNP_REL = 27
try:
    build.pin_app((b"", table(ref), "", ""))
    check(False, "a release of a board with no measured place: it must stop")
except SystemExit:
    pass
build.LNP_REL = None
check(build.pin_app((b"", table(ref), "", ""))[1] == table(ref), "no release, no place: as it is")
build.BOARD = keep

# (DevOps 2026-12-25, the FM-1's -test) a filling that does not bring mix_part_run to its size: not asked for twice;
# mix_block still comes to its place, and no build is thrown away after seven
def sim(unit, base=0x17C6):
    calls = []

    def fake(pad=0, fill=0, front=None):
        calls.append((pad, fill))
        size = base + unit * fill
        at = ref + 142 + pad + (size - base)
        return (b"", f"02000120         .text\t\t 00000000 _start\n0200a000 l     F .text\t\t {size:08x} mix_part_run\n"
                     f"{at:08x} l     F .text\t\t 00002b4a mix_block\n", "", "")
    keep_build, keep_rel, keep_board = build.build_app, build.LNP_REL, build.BOARD
    build.build_app, build.LNP_REL, build.BOARD = fake, None, "smk37"
    try:
        out = build.pin_app(fake())
    finally:
        build.build_app, build.LNP_REL, build.BOARD = keep_build, keep_rel, keep_board
    return out, calls


want = build.pin_ref("smk37:mix_part_run_size")
out, calls = sim(2, want - 12)
check((build.pin_sym(out[1], "mix_block")[0] - ref) % 4096 == 0 and build.pin_sym(out[1], "mix_part_run")[1] == want,
      "six fillings of 2 bytes: both at their places")
out, calls = sim(6, want - 22)
check((build.pin_sym(out[1], "mix_block")[0] - ref) % 4096 == 0, f"fillings of 6 bytes for 22: mix_block at its place {calls}")
check(build.pin_sym(out[1], "mix_part_run")[1] == want - 22 and len(calls) <= 7, f"and no filling kept {calls}")



# (DevOps 2026-12-25, the 2.6.3's FM-1 and Elite) calls that grow with the place: some bytes are never landed on
def jumpy(move):
    calls = []

    def fake(pad=0, fill=0, front=None):
        calls.append(pad)
        return (b"%d" % pad, f"02000120         .text\t\t 00000000 _start\n0200a000 l     F .text\t\t {want:08x} mix_part_run\n"
                             f"{ref - 542 + move(pad):08x} l     F .text\t\t 00002b4a mix_block\n", "", "")
    keep_build, keep_rel, keep_board = build.build_app, build.LNP_REL, build.BOARD
    build.build_app, build.LNP_REL, build.BOARD = fake, 27, "smk37"
    try:
        out = build.pin_app(fake())
    except SystemExit:
        return None, calls
    finally:
        build.build_app, build.LNP_REL, build.BOARD = keep_build, keep_rel, keep_board
    check(out[0] == b"%d" % calls[-1], "the build given back is the last one built (felucca.elf)")
    return (build.pin_sym(out[1], "mix_block")[0] - ref + 2048) % 4096 - 2048, calls


off, calls = jumpy(lambda p: p if p < 540 else p + 2 if p >= 542 else p - 2)
check(off == -2 or off == 2, f"never landed on: the nearest, 2 bytes away {off} {calls}")
off, calls = jumpy(lambda p: p + (4 if p == 542 else -4 if p == 538 else 2 if p == 540 else 0))
check(off == 0, f"landed on by a neighbour: found {off} {calls}")
off, calls = jumpy(lambda p: p - 10 if p <= 542 else p + 10)
check(off is None, f"far from it whatever the bytes: a release stops {off} {calls}")

# (2.7, 2026-12-26) the engines after SLICE's at their places too, whatever a filling instruction takes
def eng(shift, unit, moves=0, fits=4096):
    er, calls = build.pin_ref("fm1:supersaw_note_on"), []
    mr = build.pin_ref("fm1")

    def fake(pad=0, fill=0, front=None, eng=0):
        calls.append((pad, fill, eng))
        if eng * unit > fits:
            raise SystemExit("overflow")
        return (b"%d" % eng, (f"{er + shift + (eng * unit + 14 if eng else 0):08x} l     F .text\t\t 00000068 supersaw_note_on\n"
                f"{mr + (moves if eng else 0):08x} l     F .text\t\t 00002b4a mix_block\n") +
                (f"02054000 l     F .text\t\t {eng * unit + 2:08x} lnp_pade\n" if eng else ""), "", "")
    keep, board, last = build.build_app, build.BOARD, build.PIN_LAST
    build.build_app, build.BOARD, build.PIN_LAST = fake, "fm1", (3894, 0, None)
    try:
        out = build.pin_eng(fake())
    finally:
        build.build_app, build.BOARD, build.PIN_LAST = keep, board, last
    check(all(c[:2] == (3894, 0) for c in calls[1:]), f"mix_block's bytes kept {calls}")
    check(len(calls) == 1 or out[0] == b"%d" % calls[-1][2], "the build given back is the last one built")
    return (build.pin_sym(out[1], "supersaw_note_on")[0] - er + 2048) % 4096 - 2048, out[0]


check(build.pin_ref("fm1:supersaw_note_on") == 0x02052B6C, "the engines' measured place")
check(eng(0, 2) == (0, b"0"), "there already: nothing")
for d in (2600, 2036, 3592, 30, 4000):
    for u in (2, 4):
        o = eng(d, u)[0]
        check(abs(o) <= 2, f"{d} bytes further, {u} bytes each: {o} from its place")
check(eng(2600, 2, moves=8)[1] == b"0", "mix_block moved with them: without")
check(eng(2600, 2, fits=1000)[1] == b"0", "they do not fit: without")

# (2.7, 2026-12-26) and the constants, with the mixing's and the engines' bytes kept
def tab(shift, moves=0, fits=4096, align=4):
    tr, mr, er = (build.pin_ref(k) for k in ("fm1:JU8_G", "fm1", "fm1:supersaw_note_on"))
    calls = []

    def fake(pad=0, fill=0, front=None, eng=0, tab=0):
        calls.append((pad, fill, eng, tab))
        if tab > fits:
            raise SystemExit("overflow")
        end = 0x0205B001 + tab                              # (the code's end, then the section on its own alignment)
        base = (end + align - 1) // align * align - (0x0205B001 + align - 1) // align * align
        return (b"%d" % tab, f"{er + (moves if tab else 0):08x} l     F .text\t\t 00000068 supersaw_note_on\n"
                f"{mr:08x} l     F .text\t\t 00002b4a mix_block\n{tr + shift + base:08x} l     O .text\t\t 0000031c JU8_G\n", "", "")
    keep, board, last, le = build.build_app, build.BOARD, build.PIN_LAST, build.PIN_LAST_ENG
    build.build_app, build.BOARD, build.PIN_LAST, build.PIN_LAST_ENG = fake, "fm1", (3894, 0, None), 748
    try:
        out = build.pin_tab(fake())
    finally:
        build.build_app, build.BOARD, build.PIN_LAST, build.PIN_LAST_ENG = keep, board, last, le
    check(all(c[:3] == (3894, 0, 748) for c in calls[1:]), f"the code's bytes kept {calls}")
    check(len(calls) == 1 or out[0] == b"%d" % calls[-1][3], "the build given back is the last one built")
    return (build.pin_sym(out[1], "JU8_G")[0] - tr) % 4096, out[0]


check(tab(0) == (0, b"0"), "the constants there already: nothing")
for d in (4, 684, 1604, 3396, 4092, -9380):
    check(tab(d)[0] == 0, f"the constants {d} bytes further: at their place")
check(tab(684, moves=2)[1] == b"0", "the engines moved with them: without")
check(tab(4, fits=1000)[1] == b"0", "the constants' bytes do not fit: without")

print("lnp_pin:", "FAILED" if fails else "ok")
sys.exit(1 if fails else 0)
