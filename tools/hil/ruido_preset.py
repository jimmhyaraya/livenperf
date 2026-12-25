#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Cuanto ruido deja un preset en un acorde de 4 notas: nivel total y piso entre 3 y 16 kHz, a 0,02 0,2 0,45 0,9 y 1,4 s.

  ruido_preset.py --jim-dijo-si --preset "14:RAIN PLUCK,14:DRY PLUCK"     por el audio USB
  ruido_preset.py --emulador livenperf.wasm --preset ...                  la referencia digital
SUENA. No guarda audio: solo escribe las cifras. El piso es la mediana del espectro: los armonicos no cuentan."""
import argparse

import numpy as np

from cpu_motores import Equipo
from targets import EmuTarget, FM1Target

ACORDE = [48, 55, 60, 64]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--preset", required=True)
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    q = Equipo(t, 1, 8)
    ns = {e: [x.strip().upper() for x in n] for e, n in q.motores() if n}
    N = 8192
    try:
        for x in o.preset.split(","):
            e, n = x.split(":")
            q.carga(int(e), ns[int(e)].index(n.strip().upper()))
            t.wait(2500)
            for k in ACORDE:
                t.midi(0x90, k, 100)
            r = t.record(1900)
            for k in ACORDE:
                t.midi(0x80, k, 0)
            if r is None:
                raise SystemExit("sin audio USB")
            r = np.asarray(r, float)
            m = r.mean(1) / 32768
            z = int(np.argmax(np.abs(m) > 0.01))          # (por USB el ataque llega con la latencia de la entrada)
            v = []
            for i in (1000, 9000, 20000, 40000, 60000):
                s = m[z + i:z + i + N]
                if len(s) < N:
                    break
                S = np.abs(np.fft.rfft(s * np.hanning(N))) ** 2 * 16 / 3 / N ** 2
                f = np.fft.rfftfreq(N, 1 / 44100)
                b = (f > 3000) & (f < 16000)
                v.append("%6.1f/%6.1f" % (10 * np.log10(S.sum() + 1e-15), 10 * np.log10(np.median(S[b]) * b.sum() + 1e-15)))
            print("%-14s pico %5.1f dBFS  %s" % (n, 20 * np.log10(np.abs(r).max() / 32768 + 1e-9), "  ".join(v)), flush=True)
            t.wait(1500)
    finally:
        q.silencio()
        t.close()


if __name__ == "__main__":
    main()
