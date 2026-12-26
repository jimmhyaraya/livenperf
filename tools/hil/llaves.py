#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""A measuring build's switches (LNP_PROF, cpu1.h LNP_PF_SW_*), set and read back: they stay until the power-on, and the
counters cleared by the other scripts leave them as they are. 0 all as the version is; 4 the effects on the first core;
32 a part's voices all on one core.

  llaves.py --jim-dijo-si N"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lnp_proto as P  # noqa: E402
from targets import FM1Target  # noqa: E402

a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument("--jim-dijo-si", action="store_true", required=True)
a.add_argument("--port")
a.add_argument("n", type=int, choices=range(64))
o = a.parse_args()
t = FM1Target(o.port)
t.sysex(P.frame(P.STATS_CLR, bytes([o.n])), P.STATS_CLR)
t.stats(clear=True)
s = t.stats() or {}
t.close()
if s.get("usb_sw") != o.n:
    raise SystemExit("switches: asked %d, %s" % (o.n, s.get("usb_sw", "this is not a measuring build with counters")))
print("switches: %d" % o.n)
