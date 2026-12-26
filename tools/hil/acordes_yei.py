#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""Yei Edition, any version from 0.6.7: ten 8-note chords in a row (0.8 s, 0.2 s of silence, velocity 110, every second
one 2 semitones up) on each sound named, with its own effects and with the reverb and delay sends at 64, --veces times.

  acordes_yei.py --serie /dev/cu.X --sonidos "Strings 5,Choir Pad,Saw Arp=54,Sweep Harm=51" -o FILE.csv

  ... --sonidos "Elec Piano=42" --antes "Saw Arp=54" --espera 0.8 --acordes 30
                       --antes: another sound is picked first, 2 s before; --espera: from picking the sound to its first
                       chord; --acordes: how many in a row (30: past the 10 s after which 0.9.3 stored the pick, late)

Counters from the console's "status" (nothing else is sent to it). It SOUNDS and changes the live sound; it stores
nothing. A sound this version does not have is said and left out. pico: the longest block since power-on, in % of the
time there is (only a rise tells something); cpu: the load at the last chord's end."""
import argparse
import csv
import sys
import time

from medicion_yei import CUENTA, MITAD_US, P, Yei, nombres

ACORDE = [48, 55, 60, 64, 67, 72, 76, 79]                  # (yei_load.py's)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--serie", required=True)
    a.add_argument("--puerto", default="LIVEnPERF")
    a.add_argument("--motor", type=int, default=15, help="15: J-PRO")
    a.add_argument("--sonidos", required=True)
    a.add_argument("--veces", type=int, default=5)
    a.add_argument("--antes")
    a.add_argument("--espera", type=float, default=1.5)
    a.add_argument("--acordes", type=int, default=10)
    a.add_argument("-o", "--salida", default="acordes-yei.csv")
    o = a.parse_args()
    y = Yei(o.puerto, o.serie, 1)
    info = y.pide(1)
    print("INFO", bytes(info[:info.index(0)]).decode())
    ns = nombres(y.pide(10, [o.motor]))
    tabla = {n.strip().lower(): i for i, n in enumerate(ns)}
    filas = []

    def busca(s):
        s, _, k = s.strip().partition("=")                 # (NAME=NUMBER: NAMES may be cut short in a long list)
        return s, tabla.get(s.lower(), int(k) if k and int(k) < len(ns) else None)
    otro = busca(o.antes) if o.antes else None
    if otro and otro[1] is None:
        sys.exit("%s not in this version" % otro[0])
    try:
        for s in o.sonidos.split(","):
            s, pr = busca(s)
            if pr is None:
                print("%-12s not in this version" % s)
                continue
            for caso in ("own", "64"):
                t = {k: 0 for k in CUENTA}
                for v in range(o.veces):
                    if otro:
                        y.carga(o.motor, otro[1])
                        time.sleep(2)
                    y.carga(o.motor, pr)
                    if caso == "64":
                        for k in ("REV", "DLY"):
                            y.pon(k, 64)
                    time.sleep(o.espera)                    # (past the load and the preset's record in the flash)
                    antes = y.status()
                    if antes["preset"] in (None, ""):
                        sys.exit("status says no preset")
                    for c in range(o.acordes):
                        for n in ACORDE:
                            y.nota(n + 2 * (c % 2), 110)
                        time.sleep(0.8)
                        if c == o.acordes - 1:
                            cpu = y.status()
                        for n in ACORDE:
                            y.nota(n + 2 * (c % 2), 0)
                        time.sleep(0.2)
                    time.sleep(1.3)
                    d = y.status()
                    f = {"sonido": s, "preset": d["preset"], "efectos": caso, "vez": v + 1, "cpu": cpu["cpu_pct"],
                         "pico": round(100 * d["audio_max_us"] / MITAD_US, 1),
                         "sube": int(d["audio_max_us"] > antes["audio_max_us"]), "reinicio": int(d["uptime_ms"] < antes["uptime_ms"])}
                    f.update({k: d[k] - antes[k] for k in CUENTA})
                    for k in CUENTA:
                        t[k] += f[k]
                    filas.append(f)
                print("%-12s effects %-3s %d times: late %d, shed %d, given up %d; cpu %d, peak since power-on %.1f" % (
                    s, caso, o.veces, t["audio_late"], t["voices_shed"], t["voices_given_up"], f["cpu"], f["pico"]), flush=True)
    finally:
        y.calla()
        if filas:
            with open(o.salida, "w", newline="") as h:
                w = csv.DictWriter(h, fieldnames=list(filas[0]))
                w.writeheader()
                w.writerows(filas)


if __name__ == "__main__":
    main()
