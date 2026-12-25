#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""El ruido que se oye al comunicarse con el equipo: cuatro grupos de datos, separados por 4 s callados, sin tocar notas.

  ruido_datos.py --jim-dijo-si                  dos vueltas: la primera sin grabar, la segunda grabando el audio USB
  1  NAMES seguidos (lo que hacen los guiones al partir)     2  cargar cuatro presets
  3  STATS seguidos                                          4  mover TONE veinte veces
No guarda audio: da pico y RMS en pasos de 16 bits, callado y durante cada grupo. Lo que se oiga en los audifonos y salga en 0
aqui no esta en la senal digital: nace despues, en la salida del equipo."""
import argparse
import time

import numpy as np

from cpu_motores import NAMES, Equipo, v14
from medicion_26 import P_TFLT, TRACK_PARAM
from targets import EmuTarget, FM1Target, FS, PORT_RE


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("cambia el sonido vivo: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    q = Equipo(t, 1, 1)

    def names():
        for _ in range(3):
            for e in range(20):
                q.pide(NAMES, bytes([e]), 0.1)

    def presets():
        for p in range(4):
            q.carga(14, p)
            t.wait(300)

    def stats():
        for _ in range(60):
            t.stats()
            t.wait(20)

    def tono():
        for v in range(-40, 0, 2):
            q.pide(TRACK_PARAM, bytes([0, P_TFLT]) + v14(v))
            t.wait(50)
        q.pide(TRACK_PARAM, bytes([0, P_TFLT]) + v14(0))

    grupos = [("1 NAMES", names), ("2 presets", presets), ("3 STATS", stats), ("4 TONE", tono)]
    try:
        for vuelta in (1, 2):
            rec = None
            if vuelta == 2 and not o.emulador:
                import sounddevice as sd
                dev = next((k for k, d in enumerate(sd.query_devices())
                            if d["max_input_channels"] >= 2 and PORT_RE.search(d["name"])), None)
                if dev is None:
                    raise SystemExit("sin audio USB")
                rec = sd.rec(int(60 * FS), samplerate=FS, channels=2, dtype="int16", device=dev)
            t0 = time.time()
            marcas = []
            print("vuelta %d%s" % (vuelta, ", grabando" if rec is not None else ""), flush=True)
            t.wait(4000)
            for n, f in grupos:
                x = time.time() - t0
                f()
                marcas.append((n, x, time.time() - t0))
                print("   %-10s de %5.1f a %5.1f s" % marcas[-1], flush=True)
                t.wait(4000)
            if rec is None:
                continue
            time.sleep(0.5)
            sd.stop()
            r = np.asarray(rec, float)
            for n, x, y in [("callado", 1.0, 3.5)] + [(n, x, y + 0.5) for n, x, y in marcas]:
                z = r[int(x * FS):int(y * FS)]
                print("   %-10s pico %5d  RMS %7.2f pasos" % (n, np.abs(z).max(), np.sqrt((z ** 2).mean())), flush=True)
    finally:
        t.close()


if __name__ == "__main__":
    main()
