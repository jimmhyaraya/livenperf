#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""An upgrade with retired engines' sounds in the live song: 2.6.2 has OPS4 (19) and CHIP (3), 2.7 plays them with another.

  motor_retirado.py --jim-dijo-si --pone         on 2.6.2: a sound of each in parts 2 and 3, then 15 s for the autosave
  motor_retirado.py --jim-dijo-si --mira         after the upgrade: the three parts' engine and sound
It loads sounds in the live song, nothing else: no SAVE, no bank, no song of the setlist."""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cpu_motores import BLOQUE_US, v14  # noqa: E402
from medicion_26 import P_MUTE, TRACK_PARAM, Medidor  # noqa: E402
from targets import EmuTarget, FM1Target, TargetError  # noqa: E402

RETIRADOS = ((1, 19), (2, 3))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--pone", action="store_true")
    a.add_argument("--mira", action="store_true")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        sys.exit("--jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    m = Medidor(t, 1, "retirado")
    if o.pone:
        for k, e in RETIRADOS:
            if not m.tabla.get(e):
                raise TargetError("engine %d is not in this version" % e)
            m.parte(k)
            t.wait(300)
            ok = m.q.carga(e, 0)
            print("part %d: engine %d, %s: %s" % (k + 1, e, m.tabla[e][0], "loaded" if ok else "NOT LOADED"))
        m.parte(0)
        t.wait(15000)
    m.estado()
    for k in range(3):                                    # (each part's own sound, struck: does it use the processor?)
        m.parte(k)
        m.q.pide(TRACK_PARAM, bytes([k, P_MUTE]) + v14(0))
        t.wait(300)
        t.stats(clear=True)
        m.notas((48, 52, 55, 60), 100, 0)
        t.wait(1000)
        s = t.stats() or {}
        m.notas((48, 52, 55, 60), 0, 0)
        print("part %d: peak %.1f, voices %s" % (k + 1, 100 * s.get("audio_max_us", 0) / BLOQUE_US, s.get("voices")))
        t.wait(700)
    m.parte(0)
    m.cierra()


if __name__ == "__main__":
    main()
