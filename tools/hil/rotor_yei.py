#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Yei Edition: a J-B3 chord held while its rotor goes SLOW, FAST, STOP: 26 s recorded from the USB audio, and then two
minutes of chords without a pause, the late blocks counted.

  rotor_yei.py --jim-dijo-si --serie /dev/cu.X [--preset 640] [--sin-tocar-2-min] --salida rotor      rotor.wav, rotor.json
It SOUNDS and changes the live sound; it stores nothing. The console: only "status"."""
import argparse
import json
import sys
import time
import wave

import numpy as np

import pasaje_nucleos as PN
from yei_load import SYNTHS

ROTR, ACORDE, REPITE = 111, [48, 55, 60, 64], [48, 55, 60, 64, 67, 72, 76, 79]     # (core.h P_E7, 0.9.5)
PASOS = [(6, 1, "SLOW"), (8, 2, "FAST"), (9, 0, "STOP")]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--serie", required=True)
    a.add_argument("--port", default="Felucca")
    a.add_argument("--audio", type=int)
    a.add_argument("--preset", type=int, default=640)
    a.add_argument("--sin-tocar-2-min", action="store_true")
    a.add_argument("--salida", default="rotor")
    o = a.parse_args()
    if not o.jim_dijo_si:
        sys.exit("it sounds and changes the live sound: --jim-dijo-si is missing")
    o.emulador, o.yei = None, True
    u = PN.Uno(o)

    def rotor(v):
        x = v + 8192
        r = u.y.pide(3, [0, ROTR, x & 127, x >> 7])
        if (r[2] | r[3] << 7) - 8192 != v:
            sys.exit("the rotor did not take %d: %s" % (v, r))

    def acorde(ns, on):
        for n in ns:
            u.y.nota(n, 100 if on else 0)

    r = u.y.pide(90, [o.preset & 127, o.preset >> 7])
    if r[2] != 0 or not any(s == "J-B3" and i <= o.preset < i + n for s, i, n in SYNTHS):
        sys.exit("preset %d is not a J-B3 sound here: %s" % (o.preset, r))
    rotor(1)
    time.sleep(5)
    antes, marcas = u.y.status(), []
    u.st.start()
    time.sleep(0.5)
    t0 = time.perf_counter()
    acorde(ACORDE, True)
    try:
        for seg, v, nom in PASOS:
            rotor(v)
            marcas.append((round(time.perf_counter() - t0, 3), nom))
            time.sleep(seg)
        acorde(ACORDE, False)
        time.sleep(2)
    finally:
        u.st.stop()
        u.y.calla()
    x = np.concatenate(u.trozos)
    with wave.open(o.salida + ".wav", "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(u.fs)
        f.writeframes(np.ascontiguousarray(x).astype("<i2").tobytes())
    d = {"fs": u.fs, "marcas": marcas, "cortes_captura": u.faltas, "grabacion": {}, "dos_minutos": {}}
    s = u.y.status()
    d["grabacion"] = {k: s[k] - antes[k] for k in ("audio_late", "voices_shed", "voices_given_up")}
    print("recorded %.1f s at %d Hz, peak %.1f %%, capture gaps %d, %s, %s" % (
        len(x) / u.fs, u.fs, np.abs(x.astype(int)).max() / 327.68, u.faltas, marcas, d["grabacion"]))
    if not o.sin_tocar_2_min:
        rotor(2)
        time.sleep(5)
        antes = u.y.status()
        try:
            for c in range(150):                            # (0.8 s each, the next chord as the last goes up)
                ns = [n + 2 * (c % 2) for n in REPITE]
                acorde(ns, True)
                time.sleep(0.8)
                acorde(ns, False)
        finally:
            u.y.calla()
        s = u.y.status()
        d["dos_minutos"] = {k: s[k] - antes[k] for k in ("audio_late", "voices_shed", "voices_given_up")}
        d["reinicio"] = int(s["uptime_ms"] < antes["uptime_ms"])
        print("two minutes of 8-note chords, FAST:", d["dos_minutos"], "restarted" if d["reinicio"] else "no restart")
    with open(o.salida + ".json", "w", encoding="utf-8") as f:
        json.dump(d, f)


if __name__ == "__main__":
    main()
