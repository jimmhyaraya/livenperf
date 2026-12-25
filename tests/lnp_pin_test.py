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
print("lnp_pin:", "FAILED" if fails else "ok")
sys.exit(1 if fails else 0)
