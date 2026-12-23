#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""El tic que deja TONE a la izquierda cuando la nota termina de apagarse (RUIDO-03): el salto aislado mas grande de la cola.

  tic_tono.py --jim-dijo-si [--preset "9:TINE EP"] [--tono 0,-20,-40,-63]     por el audio USB
  tic_tono.py --emulador livenperf.wasm ...                                  la referencia digital
SUENA y cambia el sonido vivo; no guarda audio, solo escribe cifras. Un salto es aislado si pasa 8 veces a todo lo que hay de
1 a 15 ms antes y despues. dBFS del salto de una muestra a la otra; "ninguno" si no hay sobre 2 pasos de 16 bits."""
import argparse

import numpy as np

from cpu_motores import SET, Equipo, s14, v14
from medicion_26 import G_FILT, P_TFLT, TRACK, TRACK_PARAM
from targets import EmuTarget, FM1Target, TargetError

NOTAS = [36, 43, 48]


def salto(m):
    """(indice, tamano) del salto aislado mas grande"""
    d = np.abs(np.diff(m.astype(np.int64)))
    for i in np.argsort(d)[::-1][:4000]:
        if d[i] <= 2:
            break
        cerca = np.concatenate([d[max(0, i - 660):max(0, i - 44)], d[i + 44:i + 660]])
        if len(cerca) > 600 and d[i] > 8 * max(1, cerca.max()):
            return int(i), int(d[i])
    return None


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--preset", default="14:DRY PLUCK,9:TINE EP,22:ANTHEM")
    a.add_argument("--tono", default="0,-20,-40,-63")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    q = Equipo(t, 1, 8)
    ns = {e: [x.strip().upper() for x in n] for e, n in q.motores() if n}

    def pone(cmd, x, v):
        b = q.pide(cmd, bytes(x) + v14(v))
        if b is None or s14(b, 2) != v:
            raise TargetError("filtro: pedido %d, quedo %s" % (v, b and s14(b, 2)))

    try:
        q.pide(TRACK, bytes([0]))
        pone(SET, (1, G_FILT), 0)
        for x in o.preset.split(","):
            e, n = x.split(":")
            for tono in map(int, o.tono.split(",")):
                q.carga(int(e), ns[int(e)].index(n.strip().upper()))
                pone(TRACK_PARAM, (0, P_TFLT), tono)
                t.wait(1500)
                for k in NOTAS:
                    t.midi(0x90, k, 110)
                t.wait(600)
                for k in NOTAS:
                    t.midi(0x80, k, 0)
                r = t.record(6000)
                if r is None:
                    raise SystemExit("sin audio USB")
                r = np.asarray(r)
                s = [salto(r[:, c]) for c in (0, 1)]
                s = max((x for x in s if x), key=lambda x: x[1], default=None)
                fin = np.abs(r[-8820:]).max()
                print("%-12s TONE %4d  %s  al final %d pasos" % (
                    n, tono, "salto %6.1f dBFS a los %.2f s" % (20 * np.log10(s[1] / 32768), s[0] / 44100) if s else
                    "salto ninguno                ", fin), flush=True)
        pone(TRACK_PARAM, (0, P_TFLT), 0)
    finally:
        for k in NOTAS:
            t.midi(0x80, k, 0)
        t.close()


if __name__ == "__main__":
    main()
